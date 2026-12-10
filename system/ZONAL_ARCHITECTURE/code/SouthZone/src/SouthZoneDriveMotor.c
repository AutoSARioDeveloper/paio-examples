/* SouthZoneDriveMotor.c - DriveMotor of the SouthZone (rear of the vehicle), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 3) of the service DriveMotor,
 * which the RTE carries over SOME/IP to the Vehicle Computer: rear drive unit RearDriveUnit on SouthZoneCan.
 * its status goes out through the port DriveMotorStatus (sender-receiver); each operation of its port DriveMotorCommand (client-server) is served by its own runnable.
 * SouthZoneDriveMotor_Main (10 ms) reads the CAN frames of its edge ECU into the status and writes the commands into CAN frames, writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "SBCM", context "DMOT").
 *
 * Software requirements: zone.status, zone.commands, zone.can, zone.log.
 */
#include "SouthZoneDriveMotor.h"
#include "Rte_SouthZoneDriveMotor.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static DriveMotorStatus SouthZoneDriveMotor_DriveMotor;
static Bcm_TxType SouthZoneDriveMotor_DriveMotorTx;
/* the commands of the Vehicle Computer, sent to the drive unit every 10 ms */
static uint8 SouthZoneDriveMotor_ModeRequest;
static float32 SouthZoneDriveMotor_TorqueRequest;

#define SouthZoneDriveMotor_START_SEC_CODE
#include "SouthZoneDriveMotor_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *SouthZoneDriveMotor_ResultText(CommandResultType result)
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
static void SouthZoneDriveMotor_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void SouthZoneDriveMotor_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void SouthZoneDriveMotor_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    SouthZoneDriveMotor_AddText(&args, text);
    SouthZoneDriveMotor_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void SouthZoneDriveMotor_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    SouthZoneDriveMotor_AddText(&args, "CMD");
    SouthZoneDriveMotor_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    SouthZoneDriveMotor_AddText(&args, SouthZoneDriveMotor_ResultText(result));
    SouthZoneDriveMotor_Send(&args, buffer);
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
static void SouthZoneDriveMotor_Simulate(void)
{
    (void)Rte_Write_RduCommand_ModeRequest(SouthZoneDriveMotor_ModeRequest);
    (void)Rte_Write_RduCommand_TorqueRequest(Bcm_ToS16((SouthZoneDriveMotor_TorqueRequest / 0.0625f)));
}

/** zone.can: takes the CAN frames of the edge ECU into the status members (a measured value goes out with the next status write, a changed discrete member marks the status changed). */
static void SouthZoneDriveMotor_Report(void)
{
    uint8 RduStatus_Mode = 0;
    sint16 RduStatus_MotorTorque = 0;
    sint16 RduStatus_MotorSpeed = 0;
    sint16 RduStatus_MotorPower = 0;
    uint8 RduThermal_MotorTemperature = 0;
    uint8 RduThermal_CoolantTemperature = 0;
    sint16 RduThermal_MaxTorqueAvailable = 0;
    sint16 RduThermal_MinTorqueAvailable = 0;
    boolean RduThermal_Derating = 0;

    (void)Rte_Read_RduStatus_Mode(&RduStatus_Mode);
    (void)Rte_Read_RduStatus_MotorTorque(&RduStatus_MotorTorque);
    (void)Rte_Read_RduStatus_MotorSpeed(&RduStatus_MotorSpeed);
    (void)Rte_Read_RduStatus_MotorPower(&RduStatus_MotorPower);
    (void)Rte_Read_RduThermal_MotorTemperature(&RduThermal_MotorTemperature);
    (void)Rte_Read_RduThermal_CoolantTemperature(&RduThermal_CoolantTemperature);
    (void)Rte_Read_RduThermal_MaxTorqueAvailable(&RduThermal_MaxTorqueAvailable);
    (void)Rte_Read_RduThermal_MinTorqueAvailable(&RduThermal_MinTorqueAvailable);
    (void)Rte_Read_RduThermal_Derating(&RduThermal_Derating);
    Bcm_Set8(&SouthZoneDriveMotor_DriveMotor.Mode, RduStatus_Mode, &SouthZoneDriveMotor_DriveMotorTx.Changed);
    SouthZoneDriveMotor_DriveMotor.Torque = Bcm_ToS16(((float32)RduStatus_MotorTorque * 0.0625f));
    SouthZoneDriveMotor_DriveMotor.Speed = (float32)RduStatus_MotorSpeed;
    SouthZoneDriveMotor_DriveMotor.Power = Bcm_ToS16(((float32)RduStatus_MotorPower * 0.1f));
    SouthZoneDriveMotor_DriveMotor.Temperature = ((float32)RduThermal_MotorTemperature - 40.0f);
    SouthZoneDriveMotor_DriveMotor.CoolantTemperature = ((float32)RduThermal_CoolantTemperature - 40.0f);
    SouthZoneDriveMotor_DriveMotor.MaxTorqueAvailable = Bcm_ToS16(((float32)RduThermal_MaxTorqueAvailable * 0.0625f));
    SouthZoneDriveMotor_DriveMotor.MinTorqueAvailable = Bcm_ToS16(((float32)RduThermal_MinTorqueAvailable * 0.0625f));
}

/** zone.status: writes the status when it changed or is due. */
static void SouthZoneDriveMotor_WriteStatus(void)
{
    if (Bcm_TxDue(&SouthZoneDriveMotor_DriveMotorTx) != FALSE)
    {
        (void)Rte_Write_DriveMotorStatus_Status(SouthZoneDriveMotor_DriveMotor);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** SouthZoneDriveMotor_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) SouthZoneDriveMotor_Init(void)
{
    /* DriveMotor */
    SouthZoneDriveMotor_ModeRequest = MotorMode_STANDBY;
    SouthZoneDriveMotor_TorqueRequest = 0.0f;
    SouthZoneDriveMotor_DriveMotor.Mode = MotorMode_NOT_INITIALIZED;
    SouthZoneDriveMotor_DriveMotorTx.Changed = TRUE;
    SouthZoneDriveMotor_Log("SouthZoneDriveMotor started: DriveMotor of the SouthZone, SOME/IP instance id 3");
}

/** SouthZoneDriveMotor_Main (TimingEvent 10 ms): the CAN frames of its edge ECU, the status. */
FUNC(void, RTE_APPL_CODE) SouthZoneDriveMotor_Main(void)
{
    SouthZoneDriveMotor_Simulate();
    SouthZoneDriveMotor_Report();
    SouthZoneDriveMotor_WriteStatus();
}

/* ---- DriveMotor: the server runnables of its getters ---- */

/** DriveMotor.SetTorque (OperationInvokedEvent): VCS_MotCtrl setMotTq. */
FUNC(void, RTE_APPL_CODE) SouthZoneDriveMotor_DriveMotor_SetTorque(float32 Torque, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if ((Torque > 450.0f) || (Torque < -300.0f))
    {
        result = CommandResult_OUT_OF_RANGE; /* the motor's peak torque 450 Nm, regenerative 300 Nm */
    }
    else if (SouthZoneDriveMotor_ModeRequest != MotorMode_TORQUE_CONTROL)
    {
        result = CommandResult_REJECTED; /* the drive unit follows a torque in TORQUE_CONTROL only */
    }
    else
    {
        SouthZoneDriveMotor_TorqueRequest = Torque;
    }
    *Result = result;
    SouthZoneDriveMotor_LogCommand("DriveMotor.SetTorque", 1u, (sint32)Torque, 0, result);
}

/** DriveMotor.SetMode (OperationInvokedEvent): VCS_MotCtrl setMotMode. */
FUNC(void, RTE_APPL_CODE) SouthZoneDriveMotor_DriveMotor_SetMode(MotorModeType Mode, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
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
        SouthZoneDriveMotor_ModeRequest = Mode;
        if (Mode != MotorMode_TORQUE_CONTROL)
        {
            SouthZoneDriveMotor_TorqueRequest = 0.0f;
        }
    }
    *Result = result;
    SouthZoneDriveMotor_LogCommand("DriveMotor.SetMode", 1u, (sint32)Mode, 0, result);
}

/** DriveMotor.MaxPower getter (OperationInvokedEvent): {x}.MaxPower. */
FUNC(void, RTE_APPL_CODE) SouthZoneDriveMotor_DriveMotor_MaxPower_Get(P2VAR(uint16, AUTOMATIC, RTE_APPL_DATA) value)
{
    *value = 250u;
    SouthZoneDriveMotor_Log("GET DriveMotor.MaxPower");
}

/** DriveMotor.MaxTorque getter (OperationInvokedEvent): {x}.MaxTorque. */
FUNC(void, RTE_APPL_CODE) SouthZoneDriveMotor_DriveMotor_MaxTorque_Get(P2VAR(uint16, AUTOMATIC, RTE_APPL_DATA) value)
{
    *value = 450u;
    SouthZoneDriveMotor_Log("GET DriveMotor.MaxTorque");
}

/** DriveMotor.MaxRegenTorque getter (OperationInvokedEvent): {x}.MaxRegenTorque. */
FUNC(void, RTE_APPL_CODE) SouthZoneDriveMotor_DriveMotor_MaxRegenTorque_Get(P2VAR(uint16, AUTOMATIC, RTE_APPL_DATA) value)
{
    *value = 300u;
    SouthZoneDriveMotor_Log("GET DriveMotor.MaxRegenTorque");
}

#define SouthZoneDriveMotor_STOP_SEC_CODE
#include "SouthZoneDriveMotor_MemMap.h"
