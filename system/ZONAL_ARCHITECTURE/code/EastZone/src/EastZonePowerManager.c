/* EastZonePowerManager.c - ZonePowerOptimize of the EastZone (right side of the vehicle (passenger side)), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 2) of the service ZonePowerOptimize,
 * which the RTE carries over SOME/IP to the Vehicle Computer: Body and Cabin loads of the East zone.
 * its status goes out through the port ZonePowerOptimizeStatus (sender-receiver); each operation of its port ZonePowerOptimizeCommand (client-server) is served by its own runnable.
 * EastZonePowerManager_Main (10 ms) writes the zone's VehicleState frame on its CAN bus (the scenario time of the edge ECUs), writes the status, writes the zone's scenario clock (the port ScenarioClock).
 * The first power optimization request of the Vehicle Computer starts the scenario of the zone.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "EBCM", context "POWR").
 *
 * Software requirements: zone.status, zone.commands, zone.scenario, zone.can, zone.log.
 */
#include "EastZonePowerManager.h"
#include "Rte_EastZonePowerManager.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static ZonePowerOptimizeStatus EastZonePowerManager_ZonePowerOptimize;
static Bcm_TxType EastZonePowerManager_ZonePowerOptimizeTx;

/* zone.scenario: started by the first power optimization request of the Vehicle Computer */
static boolean EastZonePowerManager_ScenarioStarted;
/* the zone's scenario clock: milliseconds since the start */
static uint32 EastZonePowerManager_ScenarioMs;

#define EastZonePowerManager_START_SEC_CODE
#include "EastZonePowerManager_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *EastZonePowerManager_ResultText(CommandResultType result)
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
static void EastZonePowerManager_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void EastZonePowerManager_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void EastZonePowerManager_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZonePowerManager_AddText(&args, text);
    EastZonePowerManager_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void EastZonePowerManager_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZonePowerManager_AddText(&args, "CMD");
    EastZonePowerManager_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    EastZonePowerManager_AddText(&args, EastZonePowerManager_ResultText(result));
    EastZonePowerManager_Send(&args, buffer);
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

/* ---- the service ------------------------------------------------------------------------------- */

/** The power optimization status of one branch (BODY or CABIN). */
static PowerOptimizeStatus *EastZonePowerManager_PowerBranch(PowerOptimizeBranchType branch)
{
    return (branch == PowerOptimizeBranch_BODY) ? &EastZonePowerManager_ZonePowerOptimize.Body : &EastZonePowerManager_ZonePowerOptimize.Cabin;
}

/* ---- the scenario clock -------------------------------------------------------------------------- */

/** zone.scenario: the first power optimization request of the Vehicle Computer starts the scenario. */
static void EastZonePowerManager_StartScenario(void)
{
    if (EastZonePowerManager_ScenarioStarted == FALSE)
    {
        EastZonePowerManager_ScenarioStarted = TRUE;
        EastZonePowerManager_ScenarioMs = 0u;
        EastZonePowerManager_Log("SCENARIO started by the first power optimization request");
    }
}

/** zone.scenario: the scenario clock of the zone, which the components with a scenario stimulus read. */
static void EastZonePowerManager_Clock(void)
{
    if (EastZonePowerManager_ScenarioStarted != FALSE)
    {
        EastZonePowerManager_ScenarioMs += BCM_TICK_MS;
    }
    (void)Rte_Write_ScenarioClock_ElapsedMs(EastZonePowerManager_ScenarioMs);
}

/** zone.status: writes the status when it changed or is due. */
static void EastZonePowerManager_WriteStatus(void)
{
    if (Bcm_TxDue(&EastZonePowerManager_ZonePowerOptimizeTx) != FALSE)
    {
        (void)Rte_Write_ZonePowerOptimizeStatus_Status(EastZonePowerManager_ZonePowerOptimize);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** EastZonePowerManager_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) EastZonePowerManager_Init(void)
{
    /* ZonePowerOptimize */
    /* until the Vehicle Computer takes over, the zone optimizes its loads itself */
    EastZonePowerManager_ZonePowerOptimize.Body.IsAutoPowerOptimize = TRUE;
    EastZonePowerManager_ZonePowerOptimize.Cabin.IsAutoPowerOptimize = TRUE;
    EastZonePowerManager_ZonePowerOptimizeTx.Changed = TRUE;
    EastZonePowerManager_ScenarioStarted = FALSE;
    EastZonePowerManager_ScenarioMs = 0u;
    EastZonePowerManager_Log("EastZonePowerManager started: ZonePowerOptimize of the EastZone, SOME/IP instance id 2");
}

/** EastZonePowerManager_Main (TimingEvent 10 ms): the scenario clock, the VehicleState frame, the status. */
FUNC(void, RTE_APPL_CODE) EastZonePowerManager_Main(void)
{
    EastZonePowerManager_Clock();
    (void)Rte_Write_EzVehicleState_ScenarioTimeMs(EastZonePowerManager_ScenarioMs);
    (void)Rte_Write_EzVehicleState_PowerOptimizeLevel(EastZonePowerManager_ZonePowerOptimize.Body.PowerOptimizeLevel);
    EastZonePowerManager_WriteStatus();
}

/* ---- ZonePowerOptimize: the server runnables of ZonePowerOptimizeCommand ---- */

/** ZonePowerOptimize.SetPowerOptimizeLevel (OperationInvokedEvent): Vehicle.{branch}.PowerOptimizeLevel. */
FUNC(void, RTE_APPL_CODE) EastZonePowerManager_ZonePowerOptimize_SetPowerOptimizeLevel(PowerOptimizeBranchType Branch, uint8 PowerOptimizeLevel, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Branch > PowerOptimizeBranch_CABIN)
    {
        result = CommandResult_OUT_OF_RANGE; /* BODY or CABIN */
    }
    else if (PowerOptimizeLevel > 10u)
    {
        result = CommandResult_OUT_OF_RANGE; /* VSS range 0..10 */
    }
    else
    {
        Bcm_Set8(&EastZonePowerManager_PowerBranch(Branch)->PowerOptimizeLevel, PowerOptimizeLevel, &EastZonePowerManager_ZonePowerOptimizeTx.Changed);
        EastZonePowerManager_StartScenario();
    }
    *Result = result;
    EastZonePowerManager_LogCommand("ZonePowerOptimize.SetPowerOptimizeLevel", 2u, (sint32)Branch, (sint32)PowerOptimizeLevel, result);
}

/** ZonePowerOptimize.SetIsAutoPowerOptimize (OperationInvokedEvent): Vehicle.{branch}.IsAutoPowerOptimize. */
FUNC(void, RTE_APPL_CODE) EastZonePowerManager_ZonePowerOptimize_SetIsAutoPowerOptimize(PowerOptimizeBranchType Branch, boolean IsAutoPowerOptimize, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Branch > PowerOptimizeBranch_CABIN)
    {
        result = CommandResult_OUT_OF_RANGE; /* BODY or CABIN */
    }
    else
    {
        Bcm_SetBool(&EastZonePowerManager_PowerBranch(Branch)->IsAutoPowerOptimize, (IsAutoPowerOptimize != FALSE) ? TRUE : FALSE, &EastZonePowerManager_ZonePowerOptimizeTx.Changed);
        EastZonePowerManager_StartScenario();
    }
    *Result = result;
    EastZonePowerManager_LogCommand("ZonePowerOptimize.SetIsAutoPowerOptimize", 2u, (sint32)Branch, (sint32)IsAutoPowerOptimize, result);
}

#define EastZonePowerManager_STOP_SEC_CODE
#include "EastZonePowerManager_MemMap.h"
