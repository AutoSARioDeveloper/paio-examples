/* BrakeActuation.c - Brake pedal, brake booster and master cylinder pressure (the scripted driver). (BrakeControl, front of the vehicle, brake booster), ZONAL_ARCH example.
 *
 * BrakeActuation_Main (10 ms) presses the brake pedal while the driver brakes on the scripted road and writes the pedal and the master cylinder pressure.
 * CAN frames (on WestZone's CAN FD bus): writes BrkPedal, reads WzVehicleState.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "BRKC", context "BACT").
 */
#include "BrakeActuation.h"
#include "Rte_BrakeActuation.h"
#include "PRTE_DltArg.h"

/* ---- the model ---------------------------------------------------------------------------------- */

/* edge.scenario: the time of the scenario clock this component has run up to (ms) */
static uint32 BrakeActuation_LastMs;

#define BrakeActuation_START_SEC_CODE
#include "BrakeActuation_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** Appends a text argument (at most EDGE_LOG_TEXT_MAX characters). */
static void BrakeActuation_AddText(PRTE_DltArgBuilderType *args, const char *text)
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
    BrakeActuation_AddText(&args, text);
    (void)PRTE_DltArg_AddSint32(&args, value);
    logInfo.argCount = args.ArgCount;
    logInfo.logLevel = DLT_LOG_INFO;
    logInfo.options = 0u;
    logInfo.contextId = EDGE_DLT_CONTEXT_ID;
    logInfo.appId = EDGE_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, buffer, args.Length);
}

/** edge.log: a scenario stimulus, with its time in seconds. */
static void BrakeActuation_LogStep(uint32 seconds, const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;
    Dlt_MessageLogInfoType logInfo;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    BrakeActuation_AddText(&args, "SCENARIO");
    (void)PRTE_DltArg_AddUint32(&args, seconds);
    BrakeActuation_AddText(&args, text);
    logInfo.argCount = args.ArgCount;
    logInfo.logLevel = DLT_LOG_INFO;
    logInfo.options = 0u;
    logInfo.contextId = EDGE_DLT_CONTEXT_ID;
    logInfo.appId = EDGE_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, buffer, args.Length);
}

/* ---- helpers --------------------------------------------------------------------------------------- */

/** A float32 rounded to the nearest uint16, held inside its range. */
static uint16 Edge_ToU16(float32 value)
{
    uint16 result;

    if (value <= 0.0f)
    {
        result = 0u;
    }
    else if (value >= 65535.0f)
    {
        result = 65535u;
    }
    else
    {
        result = (uint16)(value + 0.5f);
    }
    return result;
}

/** A float32 rounded to the nearest uint8, held inside its range. */
static uint8 Edge_ToU8(float32 value)
{
    uint8 result;

    if (value <= 0.0f)
    {
        result = 0u;
    }
    else if (value >= 255.0f)
    {
        result = 255u;
    }
    else
    {
        result = (uint8)(value + 0.5f);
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

/* ---- runnables ------------------------------------------------------------------------------- */

/** BrakeActuation_Init (InitEvent): the initial state of the component. */
FUNC(void, RTE_APPL_CODE) BrakeActuation_Init(void)
{
    BrakeActuation_LastMs = 0u;
    Edge_LogValue("BrakeActuation started on BrakeControl", 0);
}

/** BrakeActuation_Main (TimingEvent 10 ms): presses the brake pedal while the driver brakes on the scripted road and writes the pedal and the master cylinder pressure. */
FUNC(void, RTE_APPL_CODE) BrakeActuation_Main(void)
{
    uint32 WzVehicleState_ScenarioTimeMs = 0;
    uint8 WzVehicleState_PowerOptimizeLevel = 0;

    (void)Rte_Read_WzVehicleState_ScenarioTimeMs(&WzVehicleState_ScenarioTimeMs);
    (void)Rte_Read_WzVehicleState_PowerOptimizeLevel(&WzVehicleState_PowerOptimizeLevel);

    /* edge.scenario: the stimuli of this component, once per period of the scenario clock */
    uint32 now = WzVehicleState_ScenarioTimeMs % 120000u;
    if (now < BrakeActuation_LastMs)
    {
        BrakeActuation_LastMs = 0u;
    }
    if ((BrakeActuation_LastMs < 45000u) && (now >= 45000u))
    {
        BrakeActuation_LogStep(45u, "The driver brakes: the brake pedal is at 30 % until 55 s; the vehicle stops at 55 s.");
    }
    BrakeActuation_LastMs = now;
    float32 t = Edge_Seconds(WzVehicleState_ScenarioTimeMs);
    float32 pedal = 0.0f;

    /* edge.brake: 30 % from 45 s to 55 s, ramped over 0.3 s */
    if ((t >= 45.0f) && (t < 55.0f))
    {
        pedal = 30.0f * Edge_Clamp((t - 45.0f) / 0.3f, 0.0f, 1.0f) * Edge_Clamp((55.0f - t) / 0.3f, 0.0f, 1.0f);
    }

    (void)Rte_Write_BrkPedal_PedalPosition(Edge_ToU8(pedal));
    (void)Rte_Write_BrkPedal_MasterCylinderPressure(Edge_ToU16((pedal * 0.8f / 0.1f)));
    (void)Rte_Write_BrkPedal_EmergencyBraking(FALSE);
}

#define BrakeActuation_STOP_SEC_CODE
#include "BrakeActuation_MemMap.h"
