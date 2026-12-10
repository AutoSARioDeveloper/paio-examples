/* EastZoneExteriorLight.c - BodyLights of the EastZone (right side of the vehicle (passenger side)), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 2) of the service BodyLights,
 * which the RTE carries over SOME/IP to the Vehicle Computer: front right lamp unit (low and high beam, daytime running, parking, front fog, right direction indicator).
 * its status goes out through the port BodyLightsStatus (sender-receiver); each operation of its port BodyLightsCommand (client-server) is served by its own runnable.
 * EastZoneExteriorLight_Main (10 ms) writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "EBCM", context "EXTL").
 *
 * Software requirements: zone.status, zone.commands, zone.log.
 */
#include "EastZoneExteriorLight.h"
#include "Rte_EastZoneExteriorLight.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static LightsStatus EastZoneExteriorLight_BodyLights;
static Bcm_TxType EastZoneExteriorLight_BodyLightsTx;

#define EastZoneExteriorLight_START_SEC_CODE
#include "EastZoneExteriorLight_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *EastZoneExteriorLight_ResultText(CommandResultType result)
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
static void EastZoneExteriorLight_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void EastZoneExteriorLight_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void EastZoneExteriorLight_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZoneExteriorLight_AddText(&args, text);
    EastZoneExteriorLight_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void EastZoneExteriorLight_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZoneExteriorLight_AddText(&args, "CMD");
    EastZoneExteriorLight_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    EastZoneExteriorLight_AddText(&args, EastZoneExteriorLight_ResultText(result));
    EastZoneExteriorLight_Send(&args, buffer);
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

/** zone.status: writes the status when it changed or is due. */
static void EastZoneExteriorLight_WriteStatus(void)
{
    if (Bcm_TxDue(&EastZoneExteriorLight_BodyLightsTx) != FALSE)
    {
        (void)Rte_Write_BodyLightsStatus_Status(EastZoneExteriorLight_BodyLights);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** EastZoneExteriorLight_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) EastZoneExteriorLight_Init(void)
{
    EastZoneExteriorLight_BodyLightsTx.Changed = TRUE;
    EastZoneExteriorLight_Log("EastZoneExteriorLight started: BodyLights of the EastZone, SOME/IP instance id 2");
}

/** EastZoneExteriorLight_Main (TimingEvent 10 ms): the status. */
FUNC(void, RTE_APPL_CODE) EastZoneExteriorLight_Main(void)
{
    EastZoneExteriorLight_WriteStatus();
}

/* ---- BodyLights: the server runnables of BodyLightsCommand ---- */

/** BodyLights.SetLightSwitch (OperationInvokedEvent): Vehicle.Body.Lights.LightSwitch. */
FUNC(void, RTE_APPL_CODE) EastZoneExteriorLight_BodyLights_SetLightSwitch(LightSwitchType LightSwitch, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (LightSwitch > LightSwitch_BEAM)
    {
        result = CommandResult_OUT_OF_RANGE; /* not a VSS light switch value */
    }
    else
    {
        result = CommandResult_NOT_SUPPORTED; /* the light switches are in the WestZone (driver side) */
    }
    *Result = result;
    EastZoneExteriorLight_LogCommand("BodyLights.SetLightSwitch", 1u, (sint32)LightSwitch, 0, result);
}

/** BodyLights.SetIsHighBeamSwitchOn (OperationInvokedEvent): Vehicle.Body.Lights.IsHighBeamSwitchOn. */
FUNC(void, RTE_APPL_CODE) EastZoneExteriorLight_BodyLights_SetIsHighBeamSwitchOn(boolean IsHighBeamSwitchOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    result = CommandResult_NOT_SUPPORTED; /* the light switches are in the WestZone (driver side) */
    *Result = result;
    EastZoneExteriorLight_LogCommand("BodyLights.SetIsHighBeamSwitchOn", 1u, (sint32)IsHighBeamSwitchOn, 0, result);
}

/** BodyLights.SetBeamIsOn (OperationInvokedEvent): Vehicle.Body.Lights.Beam.{beam}.IsOn. */
FUNC(void, RTE_APPL_CODE) EastZoneExteriorLight_BodyLights_SetBeamIsOn(BeamType Beam, boolean IsOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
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
            Bcm_SetBool(&EastZoneExteriorLight_BodyLights.Beam.Low.IsOn, (IsOn != FALSE) ? TRUE : FALSE, &EastZoneExteriorLight_BodyLightsTx.Changed);
        }
        else
        {
            Bcm_SetBool(&EastZoneExteriorLight_BodyLights.Beam.High.IsOn, (IsOn != FALSE) ? TRUE : FALSE, &EastZoneExteriorLight_BodyLightsTx.Changed);
        }
    }
    *Result = result;
    EastZoneExteriorLight_LogCommand("BodyLights.SetBeamIsOn", 2u, (sint32)Beam, (sint32)IsOn, result);
}

/** BodyLights.SetRunningIsOn (OperationInvokedEvent): Vehicle.Body.Lights.Running.IsOn. */
FUNC(void, RTE_APPL_CODE) EastZoneExteriorLight_BodyLights_SetRunningIsOn(boolean IsOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_SetBool(&EastZoneExteriorLight_BodyLights.Running.IsOn, (IsOn != FALSE) ? TRUE : FALSE, &EastZoneExteriorLight_BodyLightsTx.Changed);
    *Result = result;
    EastZoneExteriorLight_LogCommand("BodyLights.SetRunningIsOn", 1u, (sint32)IsOn, 0, result);
}

/** BodyLights.SetBackupIsOn (OperationInvokedEvent): Vehicle.Body.Lights.Backup.IsOn. */
FUNC(void, RTE_APPL_CODE) EastZoneExteriorLight_BodyLights_SetBackupIsOn(boolean IsOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    result = CommandResult_NOT_SUPPORTED; /* EastZone hosts no backup light */
    *Result = result;
    EastZoneExteriorLight_LogCommand("BodyLights.SetBackupIsOn", 1u, (sint32)IsOn, 0, result);
}

/** BodyLights.SetParkingIsOn (OperationInvokedEvent): Vehicle.Body.Lights.Parking.IsOn. */
FUNC(void, RTE_APPL_CODE) EastZoneExteriorLight_BodyLights_SetParkingIsOn(boolean IsOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_SetBool(&EastZoneExteriorLight_BodyLights.Parking.IsOn, (IsOn != FALSE) ? TRUE : FALSE, &EastZoneExteriorLight_BodyLightsTx.Changed);
    *Result = result;
    EastZoneExteriorLight_LogCommand("BodyLights.SetParkingIsOn", 1u, (sint32)IsOn, 0, result);
}

/** BodyLights.SetFogIsOn (OperationInvokedEvent): Vehicle.Body.Lights.Fog.{fog}.IsOn. */
FUNC(void, RTE_APPL_CODE) EastZoneExteriorLight_BodyLights_SetFogIsOn(FogType Fog, boolean IsOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Fog > Fog_FRONT)
    {
        result = CommandResult_OUT_OF_RANGE; /* REAR or FRONT */
    }
    else if (Fog == Fog_REAR)
    {
        result = CommandResult_NOT_SUPPORTED; /* EastZone hosts no rear fog light */
    }
    else
    {
        Bcm_SetBool(&EastZoneExteriorLight_BodyLights.Fog.Front.IsOn, (IsOn != FALSE) ? TRUE : FALSE, &EastZoneExteriorLight_BodyLightsTx.Changed);
    }
    *Result = result;
    EastZoneExteriorLight_LogCommand("BodyLights.SetFogIsOn", 2u, (sint32)Fog, (sint32)IsOn, result);
}

/** BodyLights.SetLicensePlateIsOn (OperationInvokedEvent): Vehicle.Body.Lights.LicensePlate.IsOn. */
FUNC(void, RTE_APPL_CODE) EastZoneExteriorLight_BodyLights_SetLicensePlateIsOn(boolean IsOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    result = CommandResult_NOT_SUPPORTED; /* EastZone hosts no license plate light */
    *Result = result;
    EastZoneExteriorLight_LogCommand("BodyLights.SetLicensePlateIsOn", 1u, (sint32)IsOn, 0, result);
}

/** BodyLights.SetBrakeIsActive (OperationInvokedEvent): Vehicle.Body.Lights.Brake.IsActive. */
FUNC(void, RTE_APPL_CODE) EastZoneExteriorLight_BodyLights_SetBrakeIsActive(BrakeLightActiveType IsActive, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (IsActive > BrakeLightActive_ADAPTIVE)
    {
        result = CommandResult_OUT_OF_RANGE; /* not a VSS brake light value */
    }
    else
    {
        result = CommandResult_NOT_SUPPORTED; /* EastZone hosts no brake light */
    }
    *Result = result;
    EastZoneExteriorLight_LogCommand("BodyLights.SetBrakeIsActive", 1u, (sint32)IsActive, 0, result);
}

/** BodyLights.SetHazardIsSignaling (OperationInvokedEvent): Vehicle.Body.Lights.Hazard.IsSignaling. */
FUNC(void, RTE_APPL_CODE) EastZoneExteriorLight_BodyLights_SetHazardIsSignaling(boolean IsSignaling, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_SetBool(&EastZoneExteriorLight_BodyLights.Hazard.IsSignaling, (IsSignaling != FALSE) ? TRUE : FALSE, &EastZoneExteriorLight_BodyLightsTx.Changed);
    *Result = result;
    EastZoneExteriorLight_LogCommand("BodyLights.SetHazardIsSignaling", 1u, (sint32)IsSignaling, 0, result);
}

/** BodyLights.SetDirectionIndicatorIsSignaling (OperationInvokedEvent): Vehicle.Body.Lights.DirectionIndicator.{indicator}.IsSignaling. */
FUNC(void, RTE_APPL_CODE) EastZoneExteriorLight_BodyLights_SetDirectionIndicatorIsSignaling(DirectionIndicatorType DirectionIndicator, boolean IsSignaling, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (DirectionIndicator > DirectionIndicator_RIGHT)
    {
        result = CommandResult_OUT_OF_RANGE; /* LEFT or RIGHT */
    }
    else if (DirectionIndicator != DirectionIndicator_RIGHT)
    {
        result = CommandResult_NOT_SUPPORTED; /* EastZone hosts the right indicator only */
    }
    else
    {
        if (DirectionIndicator == DirectionIndicator_LEFT)
        {
            Bcm_SetBool(&EastZoneExteriorLight_BodyLights.DirectionIndicator.Left.IsSignaling, (IsSignaling != FALSE) ? TRUE : FALSE, &EastZoneExteriorLight_BodyLightsTx.Changed);
        }
        else
        {
            Bcm_SetBool(&EastZoneExteriorLight_BodyLights.DirectionIndicator.Right.IsSignaling, (IsSignaling != FALSE) ? TRUE : FALSE, &EastZoneExteriorLight_BodyLightsTx.Changed);
        }
    }
    *Result = result;
    EastZoneExteriorLight_LogCommand("BodyLights.SetDirectionIndicatorIsSignaling", 2u, (sint32)DirectionIndicator, (sint32)IsSignaling, result);
}

#define EastZoneExteriorLight_STOP_SEC_CODE
#include "EastZoneExteriorLight_MemMap.h"
