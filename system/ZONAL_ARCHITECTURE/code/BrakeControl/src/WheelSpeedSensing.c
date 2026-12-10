/* WheelSpeedSensing.c - The four wheel speed sensors and the vehicle speed (the scripted road, with the wet patch). (BrakeControl, front of the vehicle, brake booster), ZONAL_ARCH example.
 *
 * WheelSpeedSensing_Main (10 ms) measures the four wheel speeds on the scripted road (the rear wheels slip on the wet patch) and writes them with the vehicle speed.
 * CAN frames (on WestZone's CAN FD bus): writes BrkWheelSpeed, reads WzVehicleState.
 * Links inside BrakeControl: gives WheelSpeeds.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "BRKC", context "WHSP").
 */
#include "WheelSpeedSensing.h"
#include "Rte_WheelSpeedSensing.h"
#include "PRTE_DltArg.h"

/* ---- the model ---------------------------------------------------------------------------------- */

/* edge.scenario: the time of the scenario clock this component has run up to (ms) */
static uint32 WheelSpeedSensing_LastMs;

#define WheelSpeedSensing_START_SEC_CODE
#include "WheelSpeedSensing_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** Appends a text argument (at most EDGE_LOG_TEXT_MAX characters). */
static void WheelSpeedSensing_AddText(PRTE_DltArgBuilderType *args, const char *text)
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
    WheelSpeedSensing_AddText(&args, text);
    (void)PRTE_DltArg_AddSint32(&args, value);
    logInfo.argCount = args.ArgCount;
    logInfo.logLevel = DLT_LOG_INFO;
    logInfo.options = 0u;
    logInfo.contextId = EDGE_DLT_CONTEXT_ID;
    logInfo.appId = EDGE_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, buffer, args.Length);
}

/** edge.log: a scenario stimulus, with its time in seconds. */
static void WheelSpeedSensing_LogStep(uint32 seconds, const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;
    Dlt_MessageLogInfoType logInfo;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    WheelSpeedSensing_AddText(&args, "SCENARIO");
    (void)PRTE_DltArg_AddUint32(&args, seconds);
    WheelSpeedSensing_AddText(&args, text);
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

/** WheelSpeedSensing_Init (InitEvent): the initial state of the component. */
FUNC(void, RTE_APPL_CODE) WheelSpeedSensing_Init(void)
{
    WheelSpeedSensing_LastMs = 0u;
    Edge_LogValue("WheelSpeedSensing started on BrakeControl", 0);
}

/** WheelSpeedSensing_Main (TimingEvent 10 ms): measures the four wheel speeds on the scripted road (the rear wheels slip on the wet patch) and writes them with the vehicle speed. */
FUNC(void, RTE_APPL_CODE) WheelSpeedSensing_Main(void)
{
    uint32 WzVehicleState_ScenarioTimeMs = 0;
    uint8 WzVehicleState_PowerOptimizeLevel = 0;

    (void)Rte_Read_WzVehicleState_ScenarioTimeMs(&WzVehicleState_ScenarioTimeMs);
    (void)Rte_Read_WzVehicleState_PowerOptimizeLevel(&WzVehicleState_PowerOptimizeLevel);

    /* edge.scenario: the stimuli of this component, once per period of the scenario clock */
    uint32 now = WzVehicleState_ScenarioTimeMs % 120000u;
    if (now < WheelSpeedSensing_LastMs)
    {
        WheelSpeedSensing_LastMs = 0u;
    }
    if ((WheelSpeedSensing_LastMs < 17000u) && (now >= 17000u))
    {
        WheelSpeedSensing_LogStep(17u, "The vehicle drives away: the vehicle speed rises from 0 to 60 km/h until 30 s, then stays at 60 km/h.");
    }
    if ((WheelSpeedSensing_LastMs < 28000u) && (now >= 28000u))
    {
        WheelSpeedSensing_LogStep(28u, "The rear wheels slip on a wet patch until 31 s: the rear wheel speeds are 12 % above the front ones.");
    }
    WheelSpeedSensing_LastMs = now;
    float32 t = Edge_Seconds(WzVehicleState_ScenarioTimeMs);
    float32 front = Edge_RoadSpeedKmh(t);
    float32 rear = front * Edge_RearSlip(t);

    (void)Rte_Write_WheelSpeeds_FrontAverage(front);
    (void)Rte_Write_WheelSpeeds_RearAverage(rear);
    (void)Rte_Write_BrkWheelSpeed_VehicleSpeed(Edge_ToU16((front / 0.01f)));
    (void)Rte_Write_BrkWheelSpeed_WheelSpeedFrontLeft(Edge_ToU16((front / 0.01f)));
    (void)Rte_Write_BrkWheelSpeed_WheelSpeedFrontRight(Edge_ToU16((front / 0.01f)));
    (void)Rte_Write_BrkWheelSpeed_WheelSpeedRearLeft(Edge_ToU16((rear / 0.01f)));
    (void)Rte_Write_BrkWheelSpeed_WheelSpeedRearRight(Edge_ToU16((rear / 0.01f)));
}

#define WheelSpeedSensing_STOP_SEC_CODE
#include "WheelSpeedSensing_MemMap.h"
