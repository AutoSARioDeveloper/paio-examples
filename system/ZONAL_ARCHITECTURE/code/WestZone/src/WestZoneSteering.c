/* WestZoneSteering.c - SteeringSystem of the WestZone (left side of the vehicle (driver side)), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 1) of the service SteeringSystem,
 * which the RTE carries over SOME/IP to the Vehicle Computer: electric power steering PowerSteering on WestZoneCan.
 * its status goes out through the port SteeringSystemStatus (sender-receiver); each operation of its port SteeringSystemCommand (client-server) is served by its own runnable.
 * WestZoneSteering_Main (10 ms) reads the CAN frames of its edge ECU into the status and writes the commands into CAN frames, writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "WBCM", context "STRG").
 *
 * Software requirements: zone.status, zone.commands, zone.can, zone.log.
 */
#include "WestZoneSteering.h"
#include "Rte_WestZoneSteering.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static SteeringSystemStatus WestZoneSteering_SteeringSystem;
static Bcm_TxType WestZoneSteering_SteeringSystemTx;
/* the overlay torque the Vehicle Computer requests, sent to the power steering every 10 ms */
static float32 WestZoneSteering_OverlayTorqueRequest;

#define WestZoneSteering_START_SEC_CODE
#include "WestZoneSteering_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *WestZoneSteering_ResultText(CommandResultType result)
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
static void WestZoneSteering_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void WestZoneSteering_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void WestZoneSteering_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    WestZoneSteering_AddText(&args, text);
    WestZoneSteering_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void WestZoneSteering_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    WestZoneSteering_AddText(&args, "CMD");
    WestZoneSteering_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    WestZoneSteering_AddText(&args, WestZoneSteering_ResultText(result));
    WestZoneSteering_Send(&args, buffer);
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

/** Sets a boolean status member and marks its status changed. */
static void Bcm_SetBool(boolean *member, boolean value, boolean *changed)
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
static void WestZoneSteering_Simulate(void)
{
    (void)Rte_Write_EpsCommand_OverlayTorqueRequest(Bcm_ToS16((WestZoneSteering_OverlayTorqueRequest / 0.01f)));
    (void)Rte_Write_EpsCommand_OverlayEnable((WestZoneSteering_OverlayTorqueRequest != 0.0f) ? TRUE : FALSE);
}

/** zone.can: takes the CAN frames of the edge ECU into the status members (a measured value goes out with the next status write, a changed discrete member marks the status changed). */
static void WestZoneSteering_Report(void)
{
    sint16 EpsAngle_SteeringWheelAngle = 0;
    sint16 EpsAngle_SteeringAngleSpeed = 0;
    sint16 EpsStatus_DriverTorque = 0;
    sint16 EpsStatus_AssistTorque = 0;
    sint16 EpsStatus_OverlayTorque = 0;
    boolean EpsStatus_OverlayActive = 0;

    (void)Rte_Read_EpsAngle_SteeringWheelAngle(&EpsAngle_SteeringWheelAngle);
    (void)Rte_Read_EpsAngle_SteeringAngleSpeed(&EpsAngle_SteeringAngleSpeed);
    (void)Rte_Read_EpsStatus_DriverTorque(&EpsStatus_DriverTorque);
    (void)Rte_Read_EpsStatus_AssistTorque(&EpsStatus_AssistTorque);
    (void)Rte_Read_EpsStatus_OverlayTorque(&EpsStatus_OverlayTorque);
    (void)Rte_Read_EpsStatus_OverlayActive(&EpsStatus_OverlayActive);
    WestZoneSteering_SteeringSystem.Angle = Bcm_ToS16(((float32)EpsAngle_SteeringWheelAngle * 0.1f));
    WestZoneSteering_SteeringSystem.AngleSpeed = ((float32)EpsAngle_SteeringAngleSpeed * 0.0625f);
    WestZoneSteering_SteeringSystem.DriverTorque = ((float32)EpsStatus_DriverTorque * 0.01f);
    WestZoneSteering_SteeringSystem.OverlayTorque = ((float32)EpsStatus_OverlayTorque * 0.01f);
    Bcm_SetBool(&WestZoneSteering_SteeringSystem.IsOverlayActive, EpsStatus_OverlayActive, &WestZoneSteering_SteeringSystemTx.Changed);
}

/** zone.status: writes the status when it changed or is due. */
static void WestZoneSteering_WriteStatus(void)
{
    if (Bcm_TxDue(&WestZoneSteering_SteeringSystemTx) != FALSE)
    {
        (void)Rte_Write_SteeringSystemStatus_Status(WestZoneSteering_SteeringSystem);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** WestZoneSteering_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) WestZoneSteering_Init(void)
{
    /* SteeringSystem */
    WestZoneSteering_OverlayTorqueRequest = 0.0f;
    WestZoneSteering_SteeringSystemTx.Changed = TRUE;
    WestZoneSteering_Log("WestZoneSteering started: SteeringSystem of the WestZone, SOME/IP instance id 1");
}

/** WestZoneSteering_Main (TimingEvent 10 ms): the CAN frames of its edge ECU, the status. */
FUNC(void, RTE_APPL_CODE) WestZoneSteering_Main(void)
{
    WestZoneSteering_Simulate();
    WestZoneSteering_Report();
    WestZoneSteering_WriteStatus();
}

/* ---- SteeringSystem: the server runnables of SteeringSystemCommand ---- */

/** SteeringSystem.SetOverlayTorque (OperationInvokedEvent): VCS_SteerWhl setOverlayTq. */
FUNC(void, RTE_APPL_CODE) WestZoneSteering_SteeringSystem_SetOverlayTorque(float32 Torque, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if ((Torque > 3.0f) || (Torque < -3.0f))
    {
        result = CommandResult_OUT_OF_RANGE; /* the overlay torque is limited to 3 Nm */
    }
    else
    {
        WestZoneSteering_OverlayTorqueRequest = Torque;
    }
    *Result = result;
    WestZoneSteering_LogCommand("SteeringSystem.SetOverlayTorque", 1u, (sint32)Torque, 0, result);
}

#define WestZoneSteering_STOP_SEC_CODE
#include "WestZoneSteering_MemMap.h"
