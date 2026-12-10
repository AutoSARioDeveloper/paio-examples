/* RearInverterControl.c - Inverter control of the rear motor: runs the CAAM motor modes, follows the torque request within the motor limits and measures the motor speed. (RearDriveUnit, rear axle), ZONAL_ARCH example.
 *
 * RearInverterControl_Main (10 ms) follows the mode and torque requests of its zone within the motor limits, turns the motor with the road and writes its status.
 * CAN frames (on SouthZone's CAN FD bus): writes RduStatus, reads SzVehicleState, reads RduCommand.
 * Links inside RearDriveUnit: gives RearMotorState, takes RearMotorLimits.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "RDRV", context "INVC").
 */
#include "RearInverterControl.h"
#include "Rte_RearInverterControl.h"
#include "PRTE_DltArg.h"

/* ---- the model ---------------------------------------------------------------------------------- */
static uint8 RearInverterControl_Mode;
/* edge.drive: the motor torque (Nm), following the target with the time constant 0.05 s */
static float32 RearInverterControl_Torque;

#define RearInverterControl_START_SEC_CODE
#include "RearInverterControl_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** Appends a text argument (at most EDGE_LOG_TEXT_MAX characters). */
static void RearInverterControl_AddText(PRTE_DltArgBuilderType *args, const char *text)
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
    RearInverterControl_AddText(&args, text);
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

/** edge.road: the rear wheels run 12 % faster on the wet patch from 28 s to 31 s. */
static float32 Edge_RearSlip(float32 t)
{
    return ((t >= 28.0f) && (t < 31.0f)) ? 1.12f : 1.0f;
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** RearInverterControl_Init (InitEvent): the initial state of the component. */
FUNC(void, RTE_APPL_CODE) RearInverterControl_Init(void)
{
    RearInverterControl_Mode = 0u /* NOT_INITIALIZED */;
    RearInverterControl_Torque = 0.0f;
    Edge_LogValue("RearInverterControl started on RearDriveUnit", 0);
}

/** RearInverterControl_Main (TimingEvent 10 ms): follows the mode and torque requests of its zone within the motor limits, turns the motor with the road and writes its status. */
FUNC(void, RTE_APPL_CODE) RearInverterControl_Main(void)
{
    uint32 SzVehicleState_ScenarioTimeMs = 0;
    uint8 SzVehicleState_PowerOptimizeLevel = 0;
    uint8 RduCommand_ModeRequest = 0;
    sint16 RduCommand_TorqueRequest = 0;
    float32 RearMotorLimits_MaxTorque = 0.0f;
    float32 RearMotorLimits_MinTorque = 0.0f;

    (void)Rte_Read_SzVehicleState_ScenarioTimeMs(&SzVehicleState_ScenarioTimeMs);
    (void)Rte_Read_SzVehicleState_PowerOptimizeLevel(&SzVehicleState_PowerOptimizeLevel);
    (void)Rte_Read_RduCommand_ModeRequest(&RduCommand_ModeRequest);
    (void)Rte_Read_RduCommand_TorqueRequest(&RduCommand_TorqueRequest);
    (void)Rte_Read_RearMotorLimits_MaxTorque(&RearMotorLimits_MaxTorque);
    (void)Rte_Read_RearMotorLimits_MinTorque(&RearMotorLimits_MinTorque);

    float32 t = Edge_Seconds(SzVehicleState_ScenarioTimeMs);
    uint8 request = RduCommand_ModeRequest;
    float32 target = 0.0f;
    float32 speed;

    /* edge.drive: the drive unit takes the modes the Vehicle Computer requests; it starts in STANDBY */
    if (RearInverterControl_Mode == 0u /* NOT_INITIALIZED */)
    {
        RearInverterControl_Mode = 2u /* STANDBY */;
        Edge_LogValue("MODE STANDBY", 0);
    }
    if ((request != RearInverterControl_Mode) && ((request == 2u /* STANDBY */) || (request == 3u /* HV_STANDBY */) || (request == 4u /* TORQUE_CONTROL */) || (request == 6u /* SHUT_DOWN */)))
    {
        RearInverterControl_Mode = request;
        Edge_LogValue("MODE (TT_MotorMode)", (sint32)request);
    }
    if (RearInverterControl_Mode == 4u /* TORQUE_CONTROL */)
    {
        target = Edge_Clamp(((float32)RduCommand_TorqueRequest * 0.0625f), RearMotorLimits_MinTorque, RearMotorLimits_MaxTorque);
    }
    RearInverterControl_Torque = RearInverterControl_Torque + ((target - RearInverterControl_Torque) * 0.2f);
    speed = Edge_RoadSpeedKmh(t) * Edge_RearSlip(t) * 68.209261f;

    (void)Rte_Write_RduStatus_Mode(RearInverterControl_Mode);
    (void)Rte_Write_RduStatus_MotorTorque(Edge_ToS16((RearInverterControl_Torque / 0.0625f)));
    (void)Rte_Write_RduStatus_MotorSpeed(Edge_ToS16(speed));
    (void)Rte_Write_RduStatus_MotorPower(Edge_ToS16((RearInverterControl_Torque * speed * 0.000105f / 0.1f)));
    (void)Rte_Write_RearMotorState_Torque(RearInverterControl_Torque);
    (void)Rte_Write_RearMotorState_Speed(speed);
}

#define RearInverterControl_STOP_SEC_CODE
#include "RearInverterControl_MemMap.h"
