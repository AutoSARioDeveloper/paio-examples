/* EastZoneRainLightSensor.c - RainLightSensor of the EastZone (right side of the vehicle (passenger side)), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 2) of the service RainLightSensor,
 * which the RTE carries over SOME/IP to the Vehicle Computer: rain and light sensor module.
 * its status goes out through the port RainLightSensorStatus (sender-receiver).
 * EastZoneRainLightSensor_Main (10 ms) simulates its scenario stimuli on the zone's scenario clock (the port ScenarioClock), writes the status, gives the exterior light intensity to the interior light (the port AmbientLight).
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "EBCM", context "RLSN").
 *
 * Software requirements: zone.status, zone.scenario, zone.log.
 */
#include "EastZoneRainLightSensor.h"
#include "Rte_EastZoneRainLightSensor.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static RainLightSensorStatus EastZoneRainLightSensor_RainLightSensor;
static Bcm_TxType EastZoneRainLightSensor_RainLightSensorTx;

/* zone.scenario: the time of the zone's scenario clock this component has simulated up to (ms) */
static uint32 EastZoneRainLightSensor_ScenarioMs;

#define EastZoneRainLightSensor_START_SEC_CODE
#include "EastZoneRainLightSensor_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** Appends a text argument (at most BCM_LOG_TEXT_MAX characters). */
static void EastZoneRainLightSensor_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void EastZoneRainLightSensor_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void EastZoneRainLightSensor_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZoneRainLightSensor_AddText(&args, text);
    EastZoneRainLightSensor_Send(&args, buffer);
}

/** zone.log: a scenario stimulus, with its time in seconds. */
static void EastZoneRainLightSensor_LogStep(uint32 seconds, const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZoneRainLightSensor_AddText(&args, "SCENARIO");
    (void)PRTE_DltArg_AddUint32(&args, seconds);
    EastZoneRainLightSensor_AddText(&args, text);
    EastZoneRainLightSensor_Send(&args, buffer);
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

/** A linear ramp from v0 at t0 to v1 at t1 (milliseconds). */
static float32 Bcm_Ramp(uint32 t, uint32 t0, uint32 t1, float32 v0, float32 v1)
{
    return v0 + (((v1 - v0) * (float32)(t - t0)) / (float32)(t1 - t0));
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
 * zone.scenario: the steps of the EastZone this component simulates, every 120 s of the zone's
 * scenario clock (the port ScenarioClock, 0 until the scenario starts). Every 10 ms of the clock is
 * simulated once, also when the clock moved by more than one tick since the last run.
 */
static void EastZoneRainLightSensor_Scenario(void)
{
    uint32 now = 0u;
    uint32 t;
    float32 rain;
    float32 light;

    (void)Rte_Read_ScenarioClock_ElapsedMs(&now);
    while (EastZoneRainLightSensor_ScenarioMs < now)
    {
        EastZoneRainLightSensor_ScenarioMs += BCM_TICK_MS;
        t = EastZoneRainLightSensor_ScenarioMs % BCM_SCENARIO_PERIOD_MS;
        switch (t)
        {
        case 20000u:
            EastZoneRainLightSensor_LogStep(20u, "Rain starts: the rain intensity rises from 0 to 70 % until 30 s.");
            break;
        case 25000u:
            EastZoneRainLightSensor_LogStep(25u, "Dusk: the exterior light intensity falls from 80 % to 10 % until 35 s.");
            break;
        case 55000u:
            EastZoneRainLightSensor_LogStep(55u, "The rain stops: the intensity falls to 0 until 65 s.");
            break;
        case 105000u:
            EastZoneRainLightSensor_LogStep(105u, "Daylight: the exterior light intensity rises back to 80 % until 110 s.");
            break;
        default:
            break;
        }
    }
    if (now > 0u)
    {
        t = now % BCM_SCENARIO_PERIOD_MS;
        /* the rain sensor and the exterior light sensor follow the ramps of the scenario */
        if (t < 20000u)
        {
            rain = 0.0f;
        }
        else if (t < 30000u)
        {
            rain = Bcm_Ramp(t, 20000u, 30000u, 0.0f, 70.0f);
        }
        else if (t < 55000u)
        {
            rain = 70.0f;
        }
        else if (t < 65000u)
        {
            rain = Bcm_Ramp(t, 55000u, 65000u, 70.0f, 0.0f);
        }
        else
        {
            rain = 0.0f;
        }
        if (t < 25000u)
        {
            light = 80.0f;
        }
        else if (t < 35000u)
        {
            light = Bcm_Ramp(t, 25000u, 35000u, 80.0f, 10.0f);
        }
        else if (t < 105000u)
        {
            light = 10.0f;
        }
        else if (t < 110000u)
        {
            light = Bcm_Ramp(t, 105000u, 110000u, 10.0f, 80.0f);
        }
        else
        {
            light = 80.0f;
        }
        Bcm_Set8(&EastZoneRainLightSensor_RainLightSensor.Raindetection.Intensity, (uint8)(rain + 0.5f), &EastZoneRainLightSensor_RainLightSensorTx.Changed);
        EastZoneRainLightSensor_RainLightSensor.Exterior.LightIntensity = light;
    }
}

/** zone.status: writes the status when it changed or is due. */
static void EastZoneRainLightSensor_WriteStatus(void)
{
    if (Bcm_TxDue(&EastZoneRainLightSensor_RainLightSensorTx) != FALSE)
    {
        (void)Rte_Write_RainLightSensorStatus_Status(EastZoneRainLightSensor_RainLightSensor);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** EastZoneRainLightSensor_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) EastZoneRainLightSensor_Init(void)
{
    /* RainLightSensor */
    EastZoneRainLightSensor_RainLightSensor.Raindetection.Intensity = 0u;
    EastZoneRainLightSensor_RainLightSensor.Exterior.LightIntensity = 80.0f;
    EastZoneRainLightSensor_RainLightSensorTx.Changed = TRUE;
    EastZoneRainLightSensor_ScenarioMs = 0u;
    EastZoneRainLightSensor_Log("EastZoneRainLightSensor started: RainLightSensor of the EastZone, SOME/IP instance id 2");
}

/** EastZoneRainLightSensor_Main (TimingEvent 10 ms): the scenario, the status, the exterior light. */
FUNC(void, RTE_APPL_CODE) EastZoneRainLightSensor_Main(void)
{
    EastZoneRainLightSensor_Scenario();
    EastZoneRainLightSensor_WriteStatus();
    (void)Rte_Write_AmbientLight_LightIntensity(EastZoneRainLightSensor_RainLightSensor.Exterior.LightIntensity);
}

#define EastZoneRainLightSensor_STOP_SEC_CODE
#include "EastZoneRainLightSensor_MemMap.h"
