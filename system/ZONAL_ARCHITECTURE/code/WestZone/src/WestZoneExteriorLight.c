/* WestZoneExteriorLight.c - BodyLights of the WestZone (left side of the vehicle (driver side)), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 1) of the service BodyLights,
 * which the RTE carries over SOME/IP to the Vehicle Computer: front left lamp unit (low and high beam, daytime running, parking, front fog, left direction indicator) and the light switch and high beam switch of the driver.
 * its status goes out through the port BodyLightsStatus (sender-receiver); each operation of its port BodyLightsCommand (client-server) is served by its own runnable.
 * WestZoneExteriorLight_Main (10 ms) simulates its scenario stimuli on the zone's scenario clock (the port ScenarioClock), writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "WBCM", context "EXTL").
 *
 * Software requirements: zone.status, zone.commands, zone.scenario, zone.log.
 */
#include "WestZoneExteriorLight.h"
#include "Rte_WestZoneExteriorLight.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static LightsStatus WestZoneExteriorLight_BodyLights;
static Bcm_TxType WestZoneExteriorLight_BodyLightsTx;

/* zone.scenario: the time of the zone's scenario clock this component has simulated up to (ms) */
static uint32 WestZoneExteriorLight_ScenarioMs;

#define WestZoneExteriorLight_START_SEC_CODE
#include "WestZoneExteriorLight_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *WestZoneExteriorLight_ResultText(CommandResultType result)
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
static void WestZoneExteriorLight_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void WestZoneExteriorLight_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void WestZoneExteriorLight_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    WestZoneExteriorLight_AddText(&args, text);
    WestZoneExteriorLight_Send(&args, buffer);
}

/** zone.log: a scenario stimulus, with its time in seconds. */
static void WestZoneExteriorLight_LogStep(uint32 seconds, const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    WestZoneExteriorLight_AddText(&args, "SCENARIO");
    (void)PRTE_DltArg_AddUint32(&args, seconds);
    WestZoneExteriorLight_AddText(&args, text);
    WestZoneExteriorLight_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void WestZoneExteriorLight_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    WestZoneExteriorLight_AddText(&args, "CMD");
    WestZoneExteriorLight_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    WestZoneExteriorLight_AddText(&args, WestZoneExteriorLight_ResultText(result));
    WestZoneExteriorLight_Send(&args, buffer);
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

/* ---- the scenario ------------------------------------------------------------------------------ */

/**
 * zone.scenario: the steps of the WestZone this component simulates, every 120 s of the zone's
 * scenario clock (the port ScenarioClock, 0 until the scenario starts). Every 10 ms of the clock is
 * simulated once, also when the clock moved by more than one tick since the last run.
 */
static void WestZoneExteriorLight_Scenario(void)
{
    uint32 now = 0u;
    uint32 t;

    (void)Rte_Read_ScenarioClock_ElapsedMs(&now);
    while (WestZoneExteriorLight_ScenarioMs < now)
    {
        WestZoneExteriorLight_ScenarioMs += BCM_TICK_MS;
        t = WestZoneExteriorLight_ScenarioMs % BCM_SCENARIO_PERIOD_MS;
        switch (t)
        {
        case 12000u:
            WestZoneExteriorLight_LogStep(12u, "The light switch is set to AUTO.");
            Bcm_Set8(&WestZoneExteriorLight_BodyLights.LightSwitch, LightSwitch_AUTO, &WestZoneExteriorLight_BodyLightsTx.Changed);
            break;
        case 112000u:
            WestZoneExteriorLight_LogStep(112u, "The light switch is set to OFF.");
            Bcm_Set8(&WestZoneExteriorLight_BodyLights.LightSwitch, LightSwitch_OFF, &WestZoneExteriorLight_BodyLightsTx.Changed);
            break;
        default:
            break;
        }
    }
}

/** zone.status: writes the status when it changed or is due. */
static void WestZoneExteriorLight_WriteStatus(void)
{
    if (Bcm_TxDue(&WestZoneExteriorLight_BodyLightsTx) != FALSE)
    {
        (void)Rte_Write_BodyLightsStatus_Status(WestZoneExteriorLight_BodyLights);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** WestZoneExteriorLight_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) WestZoneExteriorLight_Init(void)
{
    WestZoneExteriorLight_BodyLightsTx.Changed = TRUE;
    WestZoneExteriorLight_ScenarioMs = 0u;
    WestZoneExteriorLight_Log("WestZoneExteriorLight started: BodyLights of the WestZone, SOME/IP instance id 1");
}

/** WestZoneExteriorLight_Main (TimingEvent 10 ms): the scenario, the status. */
FUNC(void, RTE_APPL_CODE) WestZoneExteriorLight_Main(void)
{
    WestZoneExteriorLight_Scenario();
    WestZoneExteriorLight_WriteStatus();
}

/* ---- BodyLights: the server runnables of BodyLightsCommand ---- */

/** BodyLights.SetLightSwitch (OperationInvokedEvent): Vehicle.Body.Lights.LightSwitch. */
FUNC(void, RTE_APPL_CODE) WestZoneExteriorLight_BodyLights_SetLightSwitch(LightSwitchType LightSwitch, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (LightSwitch > LightSwitch_BEAM)
    {
        result = CommandResult_OUT_OF_RANGE; /* not a VSS light switch value */
    }
    else
    {
        Bcm_Set8(&WestZoneExteriorLight_BodyLights.LightSwitch, LightSwitch, &WestZoneExteriorLight_BodyLightsTx.Changed);
    }
    *Result = result;
    WestZoneExteriorLight_LogCommand("BodyLights.SetLightSwitch", 1u, (sint32)LightSwitch, 0, result);
}

/** BodyLights.SetIsHighBeamSwitchOn (OperationInvokedEvent): Vehicle.Body.Lights.IsHighBeamSwitchOn. */
FUNC(void, RTE_APPL_CODE) WestZoneExteriorLight_BodyLights_SetIsHighBeamSwitchOn(boolean IsHighBeamSwitchOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_SetBool(&WestZoneExteriorLight_BodyLights.IsHighBeamSwitchOn, (IsHighBeamSwitchOn != FALSE) ? TRUE : FALSE, &WestZoneExteriorLight_BodyLightsTx.Changed);
    *Result = result;
    WestZoneExteriorLight_LogCommand("BodyLights.SetIsHighBeamSwitchOn", 1u, (sint32)IsHighBeamSwitchOn, 0, result);
}

/** BodyLights.SetBeamIsOn (OperationInvokedEvent): Vehicle.Body.Lights.Beam.{beam}.IsOn. */
FUNC(void, RTE_APPL_CODE) WestZoneExteriorLight_BodyLights_SetBeamIsOn(BeamType Beam, boolean IsOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Beam > Beam_HIGH)
    {
        result = CommandResult_OUT_OF_RANGE; /* LOW or HIGH */
    }
    else
    {
        if (Beam == Beam_LOW)
        {
            Bcm_SetBool(&WestZoneExteriorLight_BodyLights.Beam.Low.IsOn, (IsOn != FALSE) ? TRUE : FALSE, &WestZoneExteriorLight_BodyLightsTx.Changed);
        }
        else
        {
            Bcm_SetBool(&WestZoneExteriorLight_BodyLights.Beam.High.IsOn, (IsOn != FALSE) ? TRUE : FALSE, &WestZoneExteriorLight_BodyLightsTx.Changed);
        }
    }
    *Result = result;
    WestZoneExteriorLight_LogCommand("BodyLights.SetBeamIsOn", 2u, (sint32)Beam, (sint32)IsOn, result);
}

/** BodyLights.SetRunningIsOn (OperationInvokedEvent): Vehicle.Body.Lights.Running.IsOn. */
FUNC(void, RTE_APPL_CODE) WestZoneExteriorLight_BodyLights_SetRunningIsOn(boolean IsOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_SetBool(&WestZoneExteriorLight_BodyLights.Running.IsOn, (IsOn != FALSE) ? TRUE : FALSE, &WestZoneExteriorLight_BodyLightsTx.Changed);
    *Result = result;
    WestZoneExteriorLight_LogCommand("BodyLights.SetRunningIsOn", 1u, (sint32)IsOn, 0, result);
}

/** BodyLights.SetBackupIsOn (OperationInvokedEvent): Vehicle.Body.Lights.Backup.IsOn. */
FUNC(void, RTE_APPL_CODE) WestZoneExteriorLight_BodyLights_SetBackupIsOn(boolean IsOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    result = CommandResult_NOT_SUPPORTED; /* WestZone hosts no backup light */
    *Result = result;
    WestZoneExteriorLight_LogCommand("BodyLights.SetBackupIsOn", 1u, (sint32)IsOn, 0, result);
}

/** BodyLights.SetParkingIsOn (OperationInvokedEvent): Vehicle.Body.Lights.Parking.IsOn. */
FUNC(void, RTE_APPL_CODE) WestZoneExteriorLight_BodyLights_SetParkingIsOn(boolean IsOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_SetBool(&WestZoneExteriorLight_BodyLights.Parking.IsOn, (IsOn != FALSE) ? TRUE : FALSE, &WestZoneExteriorLight_BodyLightsTx.Changed);
    *Result = result;
    WestZoneExteriorLight_LogCommand("BodyLights.SetParkingIsOn", 1u, (sint32)IsOn, 0, result);
}

/** BodyLights.SetFogIsOn (OperationInvokedEvent): Vehicle.Body.Lights.Fog.{fog}.IsOn. */
FUNC(void, RTE_APPL_CODE) WestZoneExteriorLight_BodyLights_SetFogIsOn(FogType Fog, boolean IsOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Fog > Fog_FRONT)
    {
        result = CommandResult_OUT_OF_RANGE; /* REAR or FRONT */
    }
    else if (Fog == Fog_REAR)
    {
        result = CommandResult_NOT_SUPPORTED; /* WestZone hosts no rear fog light */
    }
    else
    {
        Bcm_SetBool(&WestZoneExteriorLight_BodyLights.Fog.Front.IsOn, (IsOn != FALSE) ? TRUE : FALSE, &WestZoneExteriorLight_BodyLightsTx.Changed);
    }
    *Result = result;
    WestZoneExteriorLight_LogCommand("BodyLights.SetFogIsOn", 2u, (sint32)Fog, (sint32)IsOn, result);
}

/** BodyLights.SetLicensePlateIsOn (OperationInvokedEvent): Vehicle.Body.Lights.LicensePlate.IsOn. */
FUNC(void, RTE_APPL_CODE) WestZoneExteriorLight_BodyLights_SetLicensePlateIsOn(boolean IsOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    result = CommandResult_NOT_SUPPORTED; /* WestZone hosts no license plate light */
    *Result = result;
    WestZoneExteriorLight_LogCommand("BodyLights.SetLicensePlateIsOn", 1u, (sint32)IsOn, 0, result);
}

/** BodyLights.SetBrakeIsActive (OperationInvokedEvent): Vehicle.Body.Lights.Brake.IsActive. */
FUNC(void, RTE_APPL_CODE) WestZoneExteriorLight_BodyLights_SetBrakeIsActive(BrakeLightActiveType IsActive, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (IsActive > BrakeLightActive_ADAPTIVE)
    {
        result = CommandResult_OUT_OF_RANGE; /* not a VSS brake light value */
    }
    else
    {
        result = CommandResult_NOT_SUPPORTED; /* WestZone hosts no brake light */
    }
    *Result = result;
    WestZoneExteriorLight_LogCommand("BodyLights.SetBrakeIsActive", 1u, (sint32)IsActive, 0, result);
}

/** BodyLights.SetHazardIsSignaling (OperationInvokedEvent): Vehicle.Body.Lights.Hazard.IsSignaling. */
FUNC(void, RTE_APPL_CODE) WestZoneExteriorLight_BodyLights_SetHazardIsSignaling(boolean IsSignaling, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_SetBool(&WestZoneExteriorLight_BodyLights.Hazard.IsSignaling, (IsSignaling != FALSE) ? TRUE : FALSE, &WestZoneExteriorLight_BodyLightsTx.Changed);
    *Result = result;
    WestZoneExteriorLight_LogCommand("BodyLights.SetHazardIsSignaling", 1u, (sint32)IsSignaling, 0, result);
}

/** BodyLights.SetDirectionIndicatorIsSignaling (OperationInvokedEvent): Vehicle.Body.Lights.DirectionIndicator.{indicator}.IsSignaling. */
FUNC(void, RTE_APPL_CODE) WestZoneExteriorLight_BodyLights_SetDirectionIndicatorIsSignaling(DirectionIndicatorType DirectionIndicator, boolean IsSignaling, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (DirectionIndicator > DirectionIndicator_RIGHT)
    {
        result = CommandResult_OUT_OF_RANGE; /* LEFT or RIGHT */
    }
    else if (DirectionIndicator != DirectionIndicator_LEFT)
    {
        result = CommandResult_NOT_SUPPORTED; /* WestZone hosts the left indicator only */
    }
    else
    {
        if (DirectionIndicator == DirectionIndicator_LEFT)
        {
            Bcm_SetBool(&WestZoneExteriorLight_BodyLights.DirectionIndicator.Left.IsSignaling, (IsSignaling != FALSE) ? TRUE : FALSE, &WestZoneExteriorLight_BodyLightsTx.Changed);
        }
        else
        {
            Bcm_SetBool(&WestZoneExteriorLight_BodyLights.DirectionIndicator.Right.IsSignaling, (IsSignaling != FALSE) ? TRUE : FALSE, &WestZoneExteriorLight_BodyLightsTx.Changed);
        }
    }
    *Result = result;
    WestZoneExteriorLight_LogCommand("BodyLights.SetDirectionIndicatorIsSignaling", 2u, (sint32)DirectionIndicator, (sint32)IsSignaling, result);
}

#define WestZoneExteriorLight_STOP_SEC_CODE
#include "WestZoneExteriorLight_MemMap.h"
