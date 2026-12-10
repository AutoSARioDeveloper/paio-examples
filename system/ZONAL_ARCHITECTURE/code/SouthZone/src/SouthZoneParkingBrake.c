/* SouthZoneParkingBrake.c - ParkingBrake of the SouthZone (rear of the vehicle), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 3) of the service ParkingBrake,
 * which the RTE carries over SOME/IP to the Vehicle Computer: electric parking brake ParkingBrake on SouthZoneCan.
 * its status goes out through the port ParkingBrakeStatus (sender-receiver); each operation of its port ParkingBrakeCommand (client-server) is served by its own runnable.
 * SouthZoneParkingBrake_Main (10 ms) reads the CAN frames of its edge ECU into the status and writes the commands into CAN frames, writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "SBCM", context "EPBK").
 *
 * Software requirements: zone.status, zone.commands, zone.can, zone.log.
 */
#include "SouthZoneParkingBrake.h"
#include "Rte_SouthZoneParkingBrake.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static ParkingBrakeStatus SouthZoneParkingBrake_ParkingBrake;
static Bcm_TxType SouthZoneParkingBrake_ParkingBrakeTx;
/* the switch request (0 NEUTRAL, 1 RELEASE, 2 APPLY) and the auto apply, sent to the parking brake every 10 ms */
static uint8 SouthZoneParkingBrake_SwitchRequest;
static boolean SouthZoneParkingBrake_AutoApplyEnable;

#define SouthZoneParkingBrake_START_SEC_CODE
#include "SouthZoneParkingBrake_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *SouthZoneParkingBrake_ResultText(CommandResultType result)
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
static void SouthZoneParkingBrake_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void SouthZoneParkingBrake_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void SouthZoneParkingBrake_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    SouthZoneParkingBrake_AddText(&args, text);
    SouthZoneParkingBrake_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void SouthZoneParkingBrake_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    SouthZoneParkingBrake_AddText(&args, "CMD");
    SouthZoneParkingBrake_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    SouthZoneParkingBrake_AddText(&args, SouthZoneParkingBrake_ResultText(result));
    SouthZoneParkingBrake_Send(&args, buffer);
}

/* ---- helpers --------------------------------------------------------------------------------------- */

/** Sets an 8-bit status member (an uint8 or an enumeration) and marks its status changed. */
static void Bcm_Set8(uint8 *member, uint8 value, boolean *changed)
{
    if (*member != value)
    {
        *member = value;
        *changed = TRUE;
    }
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
static void SouthZoneParkingBrake_Simulate(void)
{
    (void)Rte_Write_EpbCommand_SwitchRequest(SouthZoneParkingBrake_SwitchRequest);
    (void)Rte_Write_EpbCommand_AutoApplyEnable(SouthZoneParkingBrake_AutoApplyEnable);
}

/** zone.can: takes the CAN frames of the edge ECU into the status members (a measured value goes out with the next status write, a changed discrete member marks the status changed). */
static void SouthZoneParkingBrake_Report(void)
{
    uint8 EpbStatus_ActuatorState = 0;
    boolean EpbStatus_Engaged = 0;
    boolean EpbStatus_AutoApplyEnabled = 0;

    (void)Rte_Read_EpbStatus_ActuatorState(&EpbStatus_ActuatorState);
    (void)Rte_Read_EpbStatus_Engaged(&EpbStatus_Engaged);
    (void)Rte_Read_EpbStatus_AutoApplyEnabled(&EpbStatus_AutoApplyEnabled);
    Bcm_Set8(&SouthZoneParkingBrake_ParkingBrake.ActuatorState, EpbStatus_ActuatorState, &SouthZoneParkingBrake_ParkingBrakeTx.Changed);
    Bcm_SetBool(&SouthZoneParkingBrake_ParkingBrake.IsEngaged, EpbStatus_Engaged, &SouthZoneParkingBrake_ParkingBrakeTx.Changed);
    Bcm_SetBool(&SouthZoneParkingBrake_ParkingBrake.IsAutoApplyEnabled, EpbStatus_AutoApplyEnabled, &SouthZoneParkingBrake_ParkingBrakeTx.Changed);
}

/** zone.status: writes the status when it changed or is due. */
static void SouthZoneParkingBrake_WriteStatus(void)
{
    if (Bcm_TxDue(&SouthZoneParkingBrake_ParkingBrakeTx) != FALSE)
    {
        (void)Rte_Write_ParkingBrakeStatus_Status(SouthZoneParkingBrake_ParkingBrake);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** SouthZoneParkingBrake_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) SouthZoneParkingBrake_Init(void)
{
    /* ParkingBrake */
    SouthZoneParkingBrake_SwitchRequest = 0u;
    SouthZoneParkingBrake_AutoApplyEnable = TRUE;
    SouthZoneParkingBrake_ParkingBrakeTx.Changed = TRUE;
    SouthZoneParkingBrake_Log("SouthZoneParkingBrake started: ParkingBrake of the SouthZone, SOME/IP instance id 3");
}

/** SouthZoneParkingBrake_Main (TimingEvent 10 ms): the CAN frames of its edge ECU, the status. */
FUNC(void, RTE_APPL_CODE) SouthZoneParkingBrake_Main(void)
{
    SouthZoneParkingBrake_Simulate();
    SouthZoneParkingBrake_Report();
    SouthZoneParkingBrake_WriteStatus();
}

/* ---- ParkingBrake: the server runnables of ParkingBrakeCommand ---- */

/** ParkingBrake.SetIsEngaged (OperationInvokedEvent): Vehicle.Chassis.ParkingBrake.IsEngaged. */
FUNC(void, RTE_APPL_CODE) SouthZoneParkingBrake_ParkingBrake_SetIsEngaged(boolean IsEngaged, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    SouthZoneParkingBrake_SwitchRequest = (IsEngaged != FALSE) ? 2u : 1u;
    *Result = result;
    SouthZoneParkingBrake_LogCommand("ParkingBrake.SetIsEngaged", 1u, (sint32)IsEngaged, 0, result);
}

/** ParkingBrake.SetIsAutoApplyEnabled (OperationInvokedEvent): Vehicle.Chassis.ParkingBrake.IsAutoApplyEnabled. */
FUNC(void, RTE_APPL_CODE) SouthZoneParkingBrake_ParkingBrake_SetIsAutoApplyEnabled(boolean IsAutoApplyEnabled, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    SouthZoneParkingBrake_AutoApplyEnable = (IsAutoApplyEnabled != FALSE) ? TRUE : FALSE;
    *Result = result;
    SouthZoneParkingBrake_LogCommand("ParkingBrake.SetIsAutoApplyEnabled", 1u, (sint32)IsAutoApplyEnabled, 0, result);
}

#define SouthZoneParkingBrake_STOP_SEC_CODE
#include "SouthZoneParkingBrake_MemMap.h"
