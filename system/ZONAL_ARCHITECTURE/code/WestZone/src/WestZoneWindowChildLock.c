/* WestZoneWindowChildLock.c - CabinWindowChildLock of the WestZone (left side of the vehicle (driver side)), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 1) of the service CabinWindowChildLock,
 * which the RTE carries over SOME/IP to the Vehicle Computer: driver door switch panel.
 * its status goes out through the port CabinWindowChildLockStatus (sender-receiver); each operation of its port CabinWindowChildLockCommand (client-server) is served by its own runnable.
 * WestZoneWindowChildLock_Main (10 ms) simulates its scenario stimuli on the zone's scenario clock (the port ScenarioClock), writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "WBCM", context "CHLK").
 *
 * Software requirements: zone.status, zone.commands, zone.scenario, zone.log.
 */
#include "WestZoneWindowChildLock.h"
#include "Rte_WestZoneWindowChildLock.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static WindowChildLockStatus WestZoneWindowChildLock_CabinWindowChildLock;
static Bcm_TxType WestZoneWindowChildLock_CabinWindowChildLockTx;

/* zone.scenario: the time of the zone's scenario clock this component has simulated up to (ms) */
static uint32 WestZoneWindowChildLock_ScenarioMs;

#define WestZoneWindowChildLock_START_SEC_CODE
#include "WestZoneWindowChildLock_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *WestZoneWindowChildLock_ResultText(CommandResultType result)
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
static void WestZoneWindowChildLock_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void WestZoneWindowChildLock_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void WestZoneWindowChildLock_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    WestZoneWindowChildLock_AddText(&args, text);
    WestZoneWindowChildLock_Send(&args, buffer);
}

/** zone.log: a scenario stimulus, with its time in seconds. */
static void WestZoneWindowChildLock_LogStep(uint32 seconds, const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    WestZoneWindowChildLock_AddText(&args, "SCENARIO");
    (void)PRTE_DltArg_AddUint32(&args, seconds);
    WestZoneWindowChildLock_AddText(&args, text);
    WestZoneWindowChildLock_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void WestZoneWindowChildLock_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    WestZoneWindowChildLock_AddText(&args, "CMD");
    WestZoneWindowChildLock_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    WestZoneWindowChildLock_AddText(&args, WestZoneWindowChildLock_ResultText(result));
    WestZoneWindowChildLock_Send(&args, buffer);
}

/* ---- helpers --------------------------------------------------------------------------------------- */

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

/* ---- the scenario ------------------------------------------------------------------------------ */

/**
 * zone.scenario: the steps of the WestZone this component simulates, every 120 s of the zone's
 * scenario clock (the port ScenarioClock, 0 until the scenario starts). Every 10 ms of the clock is
 * simulated once, also when the clock moved by more than one tick since the last run.
 */
static void WestZoneWindowChildLock_Scenario(void)
{
    uint32 now = 0u;
    uint32 t;

    (void)Rte_Read_ScenarioClock_ElapsedMs(&now);
    while (WestZoneWindowChildLock_ScenarioMs < now)
    {
        WestZoneWindowChildLock_ScenarioMs += BCM_TICK_MS;
        t = WestZoneWindowChildLock_ScenarioMs % BCM_SCENARIO_PERIOD_MS;
        switch (t)
        {
        case 40000u:
            WestZoneWindowChildLock_LogStep(40u, "The driver engages the window child lock.");
            Bcm_SetBool(&WestZoneWindowChildLock_CabinWindowChildLock.IsWindowChildLockEngaged, TRUE, &WestZoneWindowChildLock_CabinWindowChildLockTx.Changed);
            break;
        case 50000u:
            WestZoneWindowChildLock_LogStep(50u, "The window child lock is disengaged.");
            Bcm_SetBool(&WestZoneWindowChildLock_CabinWindowChildLock.IsWindowChildLockEngaged, FALSE, &WestZoneWindowChildLock_CabinWindowChildLockTx.Changed);
            break;
        default:
            break;
        }
    }
}

/** zone.status: writes the status when it changed or is due. */
static void WestZoneWindowChildLock_WriteStatus(void)
{
    if (Bcm_TxDue(&WestZoneWindowChildLock_CabinWindowChildLockTx) != FALSE)
    {
        (void)Rte_Write_CabinWindowChildLockStatus_Status(WestZoneWindowChildLock_CabinWindowChildLock);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** WestZoneWindowChildLock_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) WestZoneWindowChildLock_Init(void)
{
    WestZoneWindowChildLock_CabinWindowChildLockTx.Changed = TRUE;
    WestZoneWindowChildLock_ScenarioMs = 0u;
    WestZoneWindowChildLock_Log("WestZoneWindowChildLock started: CabinWindowChildLock of the WestZone, SOME/IP instance id 1");
}

/** WestZoneWindowChildLock_Main (TimingEvent 10 ms): the scenario, the status. */
FUNC(void, RTE_APPL_CODE) WestZoneWindowChildLock_Main(void)
{
    WestZoneWindowChildLock_Scenario();
    WestZoneWindowChildLock_WriteStatus();
}

/* ---- CabinWindowChildLock: the server runnables of CabinWindowChildLockCommand ---- */

/** CabinWindowChildLock.SetIsWindowChildLockEngaged (OperationInvokedEvent): Vehicle.Cabin.IsWindowChildLockEngaged. */
FUNC(void, RTE_APPL_CODE) WestZoneWindowChildLock_CabinWindowChildLock_SetIsWindowChildLockEngaged(boolean IsWindowChildLockEngaged, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_SetBool(&WestZoneWindowChildLock_CabinWindowChildLock.IsWindowChildLockEngaged, (IsWindowChildLockEngaged != FALSE) ? TRUE : FALSE, &WestZoneWindowChildLock_CabinWindowChildLockTx.Changed);
    *Result = result;
    WestZoneWindowChildLock_LogCommand("CabinWindowChildLock.SetIsWindowChildLockEngaged", 1u, (sint32)IsWindowChildLockEngaged, 0, result);
}

#define WestZoneWindowChildLock_STOP_SEC_CODE
#include "WestZoneWindowChildLock_MemMap.h"
