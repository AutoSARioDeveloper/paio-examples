/* ChargePortControl.c - Charging flap, cable detection and cable lock of the rear right charging port. (ChargeControl, rear right charging port), ZONAL_ARCH example.
 *
 * ChargePortControl_Main (10 ms) opens and closes the charging flap, plugs and unplugs the cable on the scenario, locks and unlocks it on request and writes the port state.
 * CAN frames (on EastZone's CAN FD bus): writes ChgPort, reads EzVehicleState, reads ChgPortCommand.
 * Links inside ChargeControl: gives ChargePortState.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "CHGC", context "PORT").
 */
#include "ChargePortControl.h"
#include "Rte_ChargePortControl.h"
#include "PRTE_DltArg.h"

/* ---- the model ---------------------------------------------------------------------------------- */
static float32 ChargePortControl_Flap;
static boolean ChargePortControl_Cable;
static float32 ChargePortControl_Lock;
static boolean ChargePortControl_FlapOpen;
static boolean ChargePortControl_Locked;
/* edge.scenario: the time of the scenario clock this component has run up to (ms) */
static uint32 ChargePortControl_LastMs;

#define ChargePortControl_START_SEC_CODE
#include "ChargePortControl_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** Appends a text argument (at most EDGE_LOG_TEXT_MAX characters). */
static void ChargePortControl_AddText(PRTE_DltArgBuilderType *args, const char *text)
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
    ChargePortControl_AddText(&args, text);
    (void)PRTE_DltArg_AddSint32(&args, value);
    logInfo.argCount = args.ArgCount;
    logInfo.logLevel = DLT_LOG_INFO;
    logInfo.options = 0u;
    logInfo.contextId = EDGE_DLT_CONTEXT_ID;
    logInfo.appId = EDGE_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, buffer, args.Length);
}

/** edge.log: a scenario stimulus, with its time in seconds. */
static void ChargePortControl_LogStep(uint32 seconds, const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;
    Dlt_MessageLogInfoType logInfo;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    ChargePortControl_AddText(&args, "SCENARIO");
    (void)PRTE_DltArg_AddUint32(&args, seconds);
    ChargePortControl_AddText(&args, text);
    logInfo.argCount = args.ArgCount;
    logInfo.logLevel = DLT_LOG_INFO;
    logInfo.options = 0u;
    logInfo.contextId = EDGE_DLT_CONTEXT_ID;
    logInfo.appId = EDGE_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, buffer, args.Length);
}

/* ---- helpers --------------------------------------------------------------------------------------- */

/** A value moved towards its target by at most one step. */
static float32 Edge_Approach(float32 value, float32 target, float32 step)
{
    float32 result;

    if (value < (target - step))
    {
        result = value + step;
    }
    else if (value > (target + step))
    {
        result = value - step;
    }
    else
    {
        result = target;
    }
    return result;
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** ChargePortControl_Init (InitEvent): the initial state of the component. */
FUNC(void, RTE_APPL_CODE) ChargePortControl_Init(void)
{
    ChargePortControl_Flap = 0.0f;
    ChargePortControl_Cable = FALSE;
    ChargePortControl_Lock = 0.0f;
    ChargePortControl_FlapOpen = FALSE;
    ChargePortControl_Locked = FALSE;
    ChargePortControl_LastMs = 0u;
    Edge_LogValue("ChargePortControl started on ChargeControl", 0);
}

/** ChargePortControl_Main (TimingEvent 10 ms): opens and closes the charging flap, plugs and unplugs the cable on the scenario, locks and unlocks it on request and writes the port state. */
FUNC(void, RTE_APPL_CODE) ChargePortControl_Main(void)
{
    uint32 EzVehicleState_ScenarioTimeMs = 0;
    uint8 EzVehicleState_PowerOptimizeLevel = 0;
    boolean ChgPortCommand_FlapOpenRequest = FALSE;
    boolean ChgPortCommand_CableLockRequest = FALSE;

    (void)Rte_Read_EzVehicleState_ScenarioTimeMs(&EzVehicleState_ScenarioTimeMs);
    (void)Rte_Read_EzVehicleState_PowerOptimizeLevel(&EzVehicleState_PowerOptimizeLevel);
    (void)Rte_Read_ChgPortCommand_FlapOpenRequest(&ChgPortCommand_FlapOpenRequest);
    (void)Rte_Read_ChgPortCommand_CableLockRequest(&ChgPortCommand_CableLockRequest);

    /* edge.scenario: the stimuli of this component, once per period of the scenario clock */
    uint32 now = EzVehicleState_ScenarioTimeMs % 120000u;
    if (now < ChargePortControl_LastMs)
    {
        ChargePortControl_LastMs = 0u;
    }
    if ((ChargePortControl_LastMs < 64000u) && (now >= 64000u))
    {
        ChargePortControl_LogStep(64u, "The charging cable of a DC charging station is plugged in.");
        if (ChargePortControl_FlapOpen != FALSE)
        {
            ChargePortControl_Cable = TRUE;
        }
        else
        {
            Edge_LogValue("SCENARIO the flap is closed: the cable is not plugged in", 0);
        }
    }
    if ((ChargePortControl_LastMs < 100000u) && (now >= 100000u))
    {
        ChargePortControl_LogStep(100u, "The charging cable is unplugged.");
        if (ChargePortControl_Locked == FALSE)
        {
            ChargePortControl_Cable = FALSE;
        }
        else
        {
            Edge_LogValue("SCENARIO the cable is locked: it stays plugged in", 0);
        }
    }
    ChargePortControl_LastMs = now;
    boolean open;
    boolean locked;

    /* edge.port: the flap moves in 0.5 s; it does not close on a plugged cable */
    if ((ChgPortCommand_FlapOpenRequest != FALSE) || (ChargePortControl_Cable != FALSE))
    {
        ChargePortControl_Flap = Edge_Approach(ChargePortControl_Flap, 1.0f, 0.02f);
    }
    else
    {
        ChargePortControl_Flap = Edge_Approach(ChargePortControl_Flap, 0.0f, 0.02f);
    }
    open = (ChargePortControl_Flap >= 1.0f) ? TRUE : FALSE;
    if (open != ChargePortControl_FlapOpen)
    {
        ChargePortControl_FlapOpen = open;
        Edge_LogValue((open != FALSE) ? "FLAP open" : "FLAP closed", 0);
    }
    /* edge.port: the lock moves in 0.2 s, only on a plugged cable */
    if ((ChgPortCommand_CableLockRequest != FALSE) && (ChargePortControl_Cable != FALSE))
    {
        ChargePortControl_Lock = Edge_Approach(ChargePortControl_Lock, 1.0f, 0.05f);
    }
    else
    {
        ChargePortControl_Lock = Edge_Approach(ChargePortControl_Lock, 0.0f, 0.05f);
    }
    locked = (ChargePortControl_Lock >= 1.0f) ? TRUE : FALSE;
    if (locked != ChargePortControl_Locked)
    {
        ChargePortControl_Locked = locked;
        Edge_LogValue((locked != FALSE) ? "CABLE locked" : "CABLE unlocked", 0);
    }

    (void)Rte_Write_ChargePortState_FlapOpen(open);
    (void)Rte_Write_ChargePortState_CableConnected(ChargePortControl_Cable);
    (void)Rte_Write_ChargePortState_CableLocked(locked);
    (void)Rte_Write_ChgPort_FlapOpen(open);
    (void)Rte_Write_ChgPort_CableConnected(ChargePortControl_Cable);
    (void)Rte_Write_ChgPort_CableLocked(locked);
}

#define ChargePortControl_STOP_SEC_CODE
#include "ChargePortControl_MemMap.h"
