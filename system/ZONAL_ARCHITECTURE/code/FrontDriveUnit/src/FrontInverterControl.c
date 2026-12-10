/* FrontInverterControl.c - Inverter control of the front motor: runs the CAAM motor modes, follows the torque request within the motor limits and measures the motor speed. (FrontDriveUnit, front axle), ZONAL_ARCH example.
 *
 * FrontInverterControl_Main (10 ms) follows the mode and torque requests of its zone within the motor limits, turns the motor with the road and writes its status.
 * CAN frames (on WestZone's CAN FD bus): writes FduStatus, reads WzVehicleState, reads FduCommand.
 * Links inside FrontDriveUnit: gives FrontMotorState, takes FrontMotorLimits.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "FDRV", context "INVC").
 */
#include "FrontInverterControl.h"
#include "Rte_FrontInverterControl.h"
#include "PRTE_DltArg.h"

/* ---- the model ---------------------------------------------------------------------------------- */
static uint8 FrontInverterControl_Mode;
/* edge.drive: the motor torque (Nm), following the target with the time constant 0.05 s */
static float32 FrontInverterControl_Torque;

#define FrontInverterControl_START_SEC_CODE
#include "FrontInverterControl_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** Appends a text argument (at most EDGE_LOG_TEXT_MAX characters). */
static void FrontInverterControl_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < EDGE_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** edge.log: a state of the component and a value, one verbose INFO message. */
static void Edge_LogValue(const char *text, sint32 value)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;
    Dlt_MessageLogInfoType logInfo;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    FrontInverterControl_AddText(&args, text);
    (void)PRTE_DltArg_AddSint32(&args, value);
    logInfo.argCount = args.ArgCount;
    logInfo.logLevel = DLT_LOG_INFO;
    logInfo.options = 0u;
    logInfo.contextId = EDGE_DLT_CONTEXT_ID;
    logInfo.appId = EDGE_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, buffer, args.Length);
}

/* ---- helpers --------------------------------------------------------------------------------------- */

/** A float32 rounded to the nearest sint16, held inside its range. */
static sint16 Edge_ToS16(float32 value)
{
    sint16 result;

    if (value <= -32768.0f)
    {
        result = -32768;
    }
    else if (value >= 32767.0f)
    {
        result = 32767;
    }
    else
    {
        result = (sint16)((value >= 0.0f) ? (value + 0.5f) : (value - 0.5f));
    }
    return result;
}

/** A float32 held inside [low, high]. */
static float32 Edge_Clamp(float32 value, float32 low, float32 high)
{
    float32 result = value;

    if (result < low)
    {
        result = low;
    }
    if (result > high)
    {
        result = high;
    }
    return result;
}

/** edge.scenario: the scenario time in seconds of the zone's clock (it repeats every 120 s). */
static float32 Edge_Seconds(uint32 ms)
{
    return (float32)(ms % 120000u) / 1000.0f;
}

/** edge.road: the vehicle speed of the scripted road at a scenario time (km/h). */
static float32 Edge_RoadSpeedKmh(float32 t)
{
    float32 speed;

    if (t < 17.0f)
    {
        speed = 0.0f;
    }
    else if (t < 30.0f)
    {
        speed = (60.0f * (t - 17.0f)) / 13.0f;
    }
    else if (t < 45.0f)
    {
        speed = 60.0f;
    }
    else if (t < 55.0f)
    {
        speed = (60.0f * (55.0f - t)) / 10.0f;
    }
    else
    {
        speed = 0.0f;
    }
    return speed;
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** FrontInverterControl_Init (InitEvent): the initial state of the component. */
FUNC(void, RTE_APPL_CODE) FrontInverterControl_Init(void)
{
    FrontInverterControl_Mode = 0u /* NOT_INITIALIZED */;
    FrontInverterControl_Torque = 0.0f;
    Edge_LogValue("FrontInverterControl started on FrontDriveUnit", 0);
}

/** FrontInverterControl_Main (TimingEvent 10 ms): follows the mode and torque requests of its zone within the motor limits, turns the motor with the road and writes its status. */
FUNC(void, RTE_APPL_CODE) FrontInverterControl_Main(void)
{
    uint32 WzVehicleState_ScenarioTimeMs = 0;
    uint8 WzVehicleState_PowerOptimizeLevel = 0;
    uint8 FduCommand_ModeRequest = 0;
    sint16 FduCommand_TorqueRequest = 0;
    float32 FrontMotorLimits_MaxTorque = 0.0f;
    float32 FrontMotorLimits_MinTorque = 0.0f;

    (void)Rte_Read_WzVehicleState_ScenarioTimeMs(&WzVehicleState_ScenarioTimeMs);
    (void)Rte_Read_WzVehicleState_PowerOptimizeLevel(&WzVehicleState_PowerOptimizeLevel);
    (void)Rte_Read_FduCommand_ModeRequest(&FduCommand_ModeRequest);
    (void)Rte_Read_FduCommand_TorqueRequest(&FduCommand_TorqueRequest);
    (void)Rte_Read_FrontMotorLimits_MaxTorque(&FrontMotorLimits_MaxTorque);
    (void)Rte_Read_FrontMotorLimits_MinTorque(&FrontMotorLimits_MinTorque);

    float32 t = Edge_Seconds(WzVehicleState_ScenarioTimeMs);
    uint8 request = FduCommand_ModeRequest;
    float32 target = 0.0f;
    float32 speed;

    /* edge.drive: the drive unit takes the modes the Vehicle Computer requests; it starts in STANDBY */
    if (FrontInverterControl_Mode == 0u /* NOT_INITIALIZED */)
    {
        FrontInverterControl_Mode = 2u /* STANDBY */;
        Edge_LogValue("MODE STANDBY", 0);
    }
    if ((request != FrontInverterControl_Mode) && ((request == 2u /* STANDBY */) || (request == 3u /* HV_STANDBY */) || (request == 4u /* TORQUE_CONTROL */) || (request == 6u /* SHUT_DOWN */)))
    {
        FrontInverterControl_Mode = request;
        Edge_LogValue("MODE (TT_MotorMode)", (sint32)request);
    }
    if (FrontInverterControl_Mode == 4u /* TORQUE_CONTROL */)
    {
        target = Edge_Clamp(((float32)FduCommand_TorqueRequest * 0.0625f), FrontMotorLimits_MinTorque, FrontMotorLimits_MaxTorque);
    }
    FrontInverterControl_Torque = FrontInverterControl_Torque + ((target - FrontInverterControl_Torque) * 0.2f);
    speed = Edge_RoadSpeedKmh(t) * 68.209261f;

    (void)Rte_Write_FduStatus_Mode(FrontInverterControl_Mode);
    (void)Rte_Write_FduStatus_MotorTorque(Edge_ToS16((FrontInverterControl_Torque / 0.0625f)));
    (void)Rte_Write_FduStatus_MotorSpeed(Edge_ToS16(speed));
    (void)Rte_Write_FduStatus_MotorPower(Edge_ToS16((FrontInverterControl_Torque * speed * 0.000105f / 0.1f)));
    (void)Rte_Write_FrontMotorState_Torque(FrontInverterControl_Torque);
    (void)Rte_Write_FrontMotorState_Speed(speed);
}

#define FrontInverterControl_STOP_SEC_CODE
#include "FrontInverterControl_MemMap.h"
