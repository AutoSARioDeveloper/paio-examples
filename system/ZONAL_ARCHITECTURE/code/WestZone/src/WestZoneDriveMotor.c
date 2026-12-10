/* WestZoneDriveMotor.c - DriveMotor of the WestZone (left side of the vehicle (driver side)), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 1) of the service DriveMotor,
 * which the RTE carries over SOME/IP to the Vehicle Computer: front drive unit FrontDriveUnit on WestZoneCan.
 * its status goes out through the port DriveMotorStatus (sender-receiver); each operation of its port DriveMotorCommand (client-server) is served by its own runnable.
 * WestZoneDriveMotor_Main (10 ms) reads the CAN frames of its edge ECU into the status and writes the commands into CAN frames, writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "WBCM", context "DMOT").
 *
 * Software requirements: zone.status, zone.commands, zone.can, zone.log.
 */
#include "WestZoneDriveMotor.h"
#include "Rte_WestZoneDriveMotor.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static DriveMotorStatus WestZoneDriveMotor_DriveMotor;
static Bcm_TxType WestZoneDriveMotor_DriveMotorTx;
/* the commands of the Vehicle Computer, sent to the drive unit every 10 ms */
static uint8 WestZoneDriveMotor_ModeRequest;
static float32 WestZoneDriveMotor_TorqueRequest;

#define WestZoneDriveMotor_START_SEC_CODE
#include "WestZoneDriveMotor_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *WestZoneDriveMotor_ResultText(CommandResultType result)
{
    const char *text;

    if (result == CommandResult_ACCEPTED)
    {
        text = "ACCEPTED";
    }
    else if (result == CommandResult_REJECTED)
    {
        text = "REJECTED";
    }
    else if (result == CommandResult_NOT_SUPPORTED)
    {
        text = "NOT_SUPPORTED";
    }
    else
    {
        text = "OUT_OF_RANGE";
    }
    return text;
}

/** Appends a text argument (at most BCM_LOG_TEXT_MAX characters). */
static void WestZoneDriveMotor_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void WestZoneDriveMotor_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
{
    Dlt_MessageLogInfoType logInfo;

    logInfo.argCount = args->ArgCount;
    logInfo.logLevel = DLT_LOG_INFO;
    logInfo.options = 0u;
    logInfo.contextId = BCM_DLT_CONTEXT_ID;
    logInfo.appId = BCM_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, buffer, args->Length);
}

/** zone.log: a state of the component. */
static void WestZoneDriveMotor_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    WestZoneDriveMotor_AddText(&args, text);
    WestZoneDriveMotor_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void WestZoneDriveMotor_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    WestZoneDriveMotor_AddText(&args, "CMD");
    WestZoneDriveMotor_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    WestZoneDriveMotor_AddText(&args, WestZoneDriveMotor_ResultText(result));
    WestZoneDriveMotor_Send(&args, buffer);
}

/* ---- helpers --------------------------------------------------------------------------------------- */

/** A float32 rounded to the nearest sint16, held inside its range. */
static sint16 Bcm_ToS16(float32 value)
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

/** Sets an 8-bit status member (an uint8 or an enumeration) and marks its status changed. */
static void Bcm_Set8(uint8 *member, uint8 value, boolean *changed)
{
    if (*member != value)
    {
        *member = value;
        *changed = TRUE;
    }
}

/** zone.status: whether a status is due (changed, or BCM_STATUS_CYCLE_MS since its last write). */
static boolean Bcm_TxDue(Bcm_TxType *tx)
{
    boolean due;

    tx->SinceMs = (uint16)(tx->SinceMs + BCM_TICK_MS);
    due = ((tx->Changed != FALSE) || (tx->SinceMs >= BCM_STATUS_CYCLE_MS)) ? TRUE : FALSE;
    if (due != FALSE)
    {
        tx->Changed = FALSE;
        tx->SinceMs = 0u;
    }
    return due;
}

/** zone.can: writes the commands of the Vehicle Computer into the CAN frames of the edge ECU. */
static void WestZoneDriveMotor_Simulate(void)
{
    (void)Rte_Write_FduCommand_ModeRequest(WestZoneDriveMotor_ModeRequest);
    (void)Rte_Write_FduCommand_TorqueRequest(Bcm_ToS16((WestZoneDriveMotor_TorqueRequest / 0.0625f)));
}

/** zone.can: takes the CAN frames of the edge ECU into the status members (a measured value goes out with the next status write, a changed discrete member marks the status changed). */
static void WestZoneDriveMotor_Report(void)
{
    uint8 FduStatus_Mode = 0;
    sint16 FduStatus_MotorTorque = 0;
    sint16 FduStatus_MotorSpeed = 0;
    sint16 FduStatus_MotorPower = 0;
    uint8 FduThermal_MotorTemperature = 0;
    uint8 FduThermal_CoolantTemperature = 0;
    sint16 FduThermal_MaxTorqueAvailable = 0;
    sint16 FduThermal_MinTorqueAvailable = 0;
    boolean FduThermal_Derating = 0;

    (void)Rte_Read_FduStatus_Mode(&FduStatus_Mode);
    (void)Rte_Read_FduStatus_MotorTorque(&FduStatus_MotorTorque);
    (void)Rte_Read_FduStatus_MotorSpeed(&FduStatus_MotorSpeed);
    (void)Rte_Read_FduStatus_MotorPower(&FduStatus_MotorPower);
    (void)Rte_Read_FduThermal_MotorTemperature(&FduThermal_MotorTemperature);
    (void)Rte_Read_FduThermal_CoolantTemperature(&FduThermal_CoolantTemperature);
    (void)Rte_Read_FduThermal_MaxTorqueAvailable(&FduThermal_MaxTorqueAvailable);
    (void)Rte_Read_FduThermal_MinTorqueAvailable(&FduThermal_MinTorqueAvailable);
    (void)Rte_Read_FduThermal_Derating(&FduThermal_Derating);
    Bcm_Set8(&WestZoneDriveMotor_DriveMotor.Mode, FduStatus_Mode, &WestZoneDriveMotor_DriveMotorTx.Changed);
    WestZoneDriveMotor_DriveMotor.Torque = Bcm_ToS16(((float32)FduStatus_MotorTorque * 0.0625f));
    WestZoneDriveMotor_DriveMotor.Speed = (float32)FduStatus_MotorSpeed;
    WestZoneDriveMotor_DriveMotor.Power = Bcm_ToS16(((float32)FduStatus_MotorPower * 0.1f));
    WestZoneDriveMotor_DriveMotor.Temperature = ((float32)FduThermal_MotorTemperature - 40.0f);
    WestZoneDriveMotor_DriveMotor.CoolantTemperature = ((float32)FduThermal_CoolantTemperature - 40.0f);
    WestZoneDriveMotor_DriveMotor.MaxTorqueAvailable = Bcm_ToS16(((float32)FduThermal_MaxTorqueAvailable * 0.0625f));
    WestZoneDriveMotor_DriveMotor.MinTorqueAvailable = Bcm_ToS16(((float32)FduThermal_MinTorqueAvailable * 0.0625f));
}

/** zone.status: writes the status when it changed or is due. */
static void WestZoneDriveMotor_WriteStatus(void)
{
    if (Bcm_TxDue(&WestZoneDriveMotor_DriveMotorTx) != FALSE)
    {
        (void)Rte_Write_DriveMotorStatus_Status(WestZoneDriveMotor_DriveMotor);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** WestZoneDriveMotor_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) WestZoneDriveMotor_Init(void)
{
    /* DriveMotor */
    WestZoneDriveMotor_ModeRequest = MotorMode_STANDBY;
    WestZoneDriveMotor_TorqueRequest = 0.0f;
    WestZoneDriveMotor_DriveMotor.Mode = MotorMode_NOT_INITIALIZED;
    WestZoneDriveMotor_DriveMotorTx.Changed = TRUE;
    WestZoneDriveMotor_Log("WestZoneDriveMotor started: DriveMotor of the WestZone, SOME/IP instance id 1");
}

/** WestZoneDriveMotor_Main (TimingEvent 10 ms): the CAN frames of its edge ECU, the status. */
FUNC(void, RTE_APPL_CODE) WestZoneDriveMotor_Main(void)
{
    WestZoneDriveMotor_Simulate();
    WestZoneDriveMotor_Report();
    WestZoneDriveMotor_WriteStatus();
}

/* ---- DriveMotor: the server runnables of its getters ---- */

/** DriveMotor.SetTorque (OperationInvokedEvent): VCS_MotCtrl setMotTq. */
FUNC(void, RTE_APPL_CODE) WestZoneDriveMotor_DriveMotor_SetTorque(float32 Torque, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if ((Torque > 330.0f) || (Torque < -200.0f))
    {
        result = CommandResult_OUT_OF_RANGE; /* the motor's peak torque 330 Nm, regenerative 200 Nm */
    }
    else if (WestZoneDriveMotor_ModeRequest != MotorMode_TORQUE_CONTROL)
    {
        result = CommandResult_REJECTED; /* the drive unit follows a torque in TORQUE_CONTROL only */
    }
    else
    {
        WestZoneDriveMotor_TorqueRequest = Torque;
    }
    *Result = result;
    WestZoneDriveMotor_LogCommand("DriveMotor.SetTorque", 1u, (sint32)Torque, 0, result);
}

/** DriveMotor.SetMode (OperationInvokedEvent): VCS_MotCtrl setMotMode. */
FUNC(void, RTE_APPL_CODE) WestZoneDriveMotor_DriveMotor_SetMode(MotorModeType Mode, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Mode > MotorMode_AUX_HEAT)
    {
        result = CommandResult_OUT_OF_RANGE; /* not a motor mode */
    }
    else if ((Mode != MotorMode_STANDBY) && (Mode != MotorMode_HV_STANDBY) && (Mode != MotorMode_TORQUE_CONTROL) && (Mode != MotorMode_SHUT_DOWN))
    {
        result = CommandResult_NOT_SUPPORTED; /* the Vehicle Computer requests STANDBY, HV_STANDBY, TORQUE_CONTROL or SHUT_DOWN */
    }
    else
    {
        WestZoneDriveMotor_ModeRequest = Mode;
        if (Mode != MotorMode_TORQUE_CONTROL)
        {
            WestZoneDriveMotor_TorqueRequest = 0.0f;
        }
    }
    *Result = result;
    WestZoneDriveMotor_LogCommand("DriveMotor.SetMode", 1u, (sint32)Mode, 0, result);
}

/** DriveMotor.MaxPower getter (OperationInvokedEvent): {x}.MaxPower. */
FUNC(void, RTE_APPL_CODE) WestZoneDriveMotor_DriveMotor_MaxPower_Get(P2VAR(uint16, AUTOMATIC, RTE_APPL_DATA) value)
{
    *value = 150u;
    WestZoneDriveMotor_Log("GET DriveMotor.MaxPower");
}

/** DriveMotor.MaxTorque getter (OperationInvokedEvent): {x}.MaxTorque. */
FUNC(void, RTE_APPL_CODE) WestZoneDriveMotor_DriveMotor_MaxTorque_Get(P2VAR(uint16, AUTOMATIC, RTE_APPL_DATA) value)
{
    *value = 330u;
    WestZoneDriveMotor_Log("GET DriveMotor.MaxTorque");
}

/** DriveMotor.MaxRegenTorque getter (OperationInvokedEvent): {x}.MaxRegenTorque. */
FUNC(void, RTE_APPL_CODE) WestZoneDriveMotor_DriveMotor_MaxRegenTorque_Get(P2VAR(uint16, AUTOMATIC, RTE_APPL_DATA) value)
{
    *value = 200u;
    WestZoneDriveMotor_Log("GET DriveMotor.MaxRegenTorque");
}

#define WestZoneDriveMotor_STOP_SEC_CODE
#include "WestZoneDriveMotor_MemMap.h"
