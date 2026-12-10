/* EastZoneWindshield.c - BodyWindshield of the EastZone (right side of the vehicle (passenger side)), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 2) of the service BodyWindshield,
 * which the RTE carries over SOME/IP to the Vehicle Computer: front windshield (heater, wipers, washer).
 * its status goes out through the port BodyWindshieldStatus (sender-receiver); each operation of its port BodyWindshieldCommand (client-server) is served by its own runnable.
 * EastZoneWindshield_Main (10 ms) simulates its scenario stimuli on the zone's scenario clock (the port ScenarioClock), simulates its actuators, writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "EBCM", context "WSHD").
 *
 * Software requirements: zone.status, zone.commands, zone.simulation, zone.scenario, zone.log.
 */
#include "EastZoneWindshield.h"
#include "Rte_EastZoneWindshield.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static WindshieldStatus EastZoneWindshield_BodyWindshield;
static Bcm_TxType EastZoneWindshield_BodyWindshieldTx;
/* the main wiper blade: its angle in degrees (0 = park position) and its sweep direction */
static float32 EastZoneWindshield_BladeAngle;
static boolean EastZoneWindshield_BladeRising;

/* zone.scenario: the time of the zone's scenario clock this component has simulated up to (ms) */
static uint32 EastZoneWindshield_ScenarioMs;

#define EastZoneWindshield_START_SEC_CODE
#include "EastZoneWindshield_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *EastZoneWindshield_ResultText(CommandResultType result)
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
static void EastZoneWindshield_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void EastZoneWindshield_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void EastZoneWindshield_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZoneWindshield_AddText(&args, text);
    EastZoneWindshield_Send(&args, buffer);
}

/** zone.log: a scenario stimulus, with its time in seconds. */
static void EastZoneWindshield_LogStep(uint32 seconds, const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZoneWindshield_AddText(&args, "SCENARIO");
    (void)PRTE_DltArg_AddUint32(&args, seconds);
    EastZoneWindshield_AddText(&args, text);
    EastZoneWindshield_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void EastZoneWindshield_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZoneWindshield_AddText(&args, "CMD");
    EastZoneWindshield_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    EastZoneWindshield_AddText(&args, EastZoneWindshield_ResultText(result));
    EastZoneWindshield_Send(&args, buffer);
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

/**
 * zone.simulation: in WIPE the blade sweeps between 0 and 90 degrees at the commanded frequency
 * (up and down once per cycle, f cycles per minute); in every other mode it returns to its park
 * position (or to the commanded target position) at 60 cycles per minute. The blade angle and the
 * drive current are analog values: they go out with the periodic status, the flags when they change.
 */
static void EastZoneWindshield_WiperStep(void)
{
    WiperSystemStatus *sys = &EastZoneWindshield_BodyWindshield.Wiping.System;
    float32 stepDeg;
    float32 target;
    boolean wiping = FALSE;

    if ((sys->Mode == WiperSystemMode_WIPE) && (sys->Frequency > 0u))
    {
        /* 180 degrees per cycle, f cycles per minute, a 10 ms step */
        stepDeg = (180.0f * (float32)sys->Frequency) / 6000.0f;
        target = (EastZoneWindshield_BladeRising != FALSE) ? 90.0f : 0.0f;
        wiping = TRUE;
    }
    else
    {
        stepDeg = 1.8f;
        target = sys->TargetPosition;
    }
    if (EastZoneWindshield_BladeAngle < target)
    {
        EastZoneWindshield_BladeAngle = ((EastZoneWindshield_BladeAngle + stepDeg) > target) ? target : (EastZoneWindshield_BladeAngle + stepDeg);
    }
    else if (EastZoneWindshield_BladeAngle > target)
    {
        EastZoneWindshield_BladeAngle = ((EastZoneWindshield_BladeAngle - stepDeg) < target) ? target : (EastZoneWindshield_BladeAngle - stepDeg);
    }
    else if (wiping != FALSE)
    {
        /* the blade reached the end of its sweep: it turns */
        EastZoneWindshield_BladeRising = (EastZoneWindshield_BladeRising != FALSE) ? FALSE : TRUE;
    }
    else
    {
        /* at its park or target position */
    }
    if (wiping != FALSE)
    {
        sys->TargetPosition = target;
    }
    sys->ActualPosition = EastZoneWindshield_BladeAngle;
    sys->DriveCurrent = (EastZoneWindshield_BladeAngle != target) ? 2.5f : 0.0f;
    Bcm_SetBool(&sys->IsWiping, wiping, &EastZoneWindshield_BodyWindshieldTx.Changed);
    Bcm_SetBool(&sys->IsEndingWipeCycle, ((wiping == FALSE) && (EastZoneWindshield_BladeAngle > 0.0f)) ? TRUE : FALSE, &EastZoneWindshield_BodyWindshieldTx.Changed);
    Bcm_SetBool(&sys->IsPositionReached, ((wiping == FALSE) && (EastZoneWindshield_BladeAngle == target)) ? TRUE : FALSE, &EastZoneWindshield_BodyWindshieldTx.Changed);
}

/* ---- the scenario ------------------------------------------------------------------------------ */

/**
 * zone.scenario: the steps of the EastZone this component simulates, every 120 s of the zone's
 * scenario clock (the port ScenarioClock, 0 until the scenario starts). Every 10 ms of the clock is
 * simulated once, also when the clock moved by more than one tick since the last run.
 */
static void EastZoneWindshield_Scenario(void)
{
    uint32 now = 0u;
    uint32 t;

    (void)Rte_Read_ScenarioClock_ElapsedMs(&now);
    while (EastZoneWindshield_ScenarioMs < now)
    {
        EastZoneWindshield_ScenarioMs += BCM_TICK_MS;
        t = EastZoneWindshield_ScenarioMs % BCM_SCENARIO_PERIOD_MS;
        switch (t)
        {
        case 15000u:
            EastZoneWindshield_LogStep(15u, "The wiper stalk is set to RAIN_SENSOR.");
            Bcm_Set8(&EastZoneWindshield_BodyWindshield.Wiping.Mode, WipingMode_RAIN_SENSOR, &EastZoneWindshield_BodyWindshieldTx.Changed);
            break;
        default:
            break;
        }
    }
}

/** zone.simulation: one 10 ms step of the actuators. */
static void EastZoneWindshield_Simulate(void)
{
    EastZoneWindshield_WiperStep();
}

/** zone.status: writes the status when it changed or is due. */
static void EastZoneWindshield_WriteStatus(void)
{
    if (Bcm_TxDue(&EastZoneWindshield_BodyWindshieldTx) != FALSE)
    {
        (void)Rte_Write_BodyWindshieldStatus_Status(EastZoneWindshield_BodyWindshield);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** EastZoneWindshield_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) EastZoneWindshield_Init(void)
{
    /* BodyWindshield */
    EastZoneWindshield_BodyWindshield.Wiping.Mode = WipingMode_OFF;
    EastZoneWindshield_BodyWindshield.Wiping.WiperWear = 10u;
    EastZoneWindshield_BodyWindshield.Wiping.System.Mode = WiperSystemMode_STOP_HOLD;
    EastZoneWindshield_BodyWindshield.Wiping.System.IsPositionReached = TRUE;
    EastZoneWindshield_BodyWindshield.WasherFluid.Level = 80u;
    EastZoneWindshield_BladeAngle = 0.0f;
    EastZoneWindshield_BladeRising = TRUE;
    EastZoneWindshield_BodyWindshieldTx.Changed = TRUE;
    EastZoneWindshield_ScenarioMs = 0u;
    EastZoneWindshield_Log("EastZoneWindshield started: BodyWindshield of the EastZone, SOME/IP instance id 2");
}

/** EastZoneWindshield_Main (TimingEvent 10 ms): the scenario, the actuators, the status. */
FUNC(void, RTE_APPL_CODE) EastZoneWindshield_Main(void)
{
    EastZoneWindshield_Scenario();
    EastZoneWindshield_Simulate();
    EastZoneWindshield_WriteStatus();
}

/* ---- BodyWindshield: the server runnables of BodyWindshieldCommand ---- */

/** BodyWindshield.SetIsHeatingOn (OperationInvokedEvent): Vehicle.Body.Windshield.{instance}.IsHeatingOn. */
FUNC(void, RTE_APPL_CODE) EastZoneWindshield_BodyWindshield_SetIsHeatingOn(boolean IsHeatingOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_SetBool(&EastZoneWindshield_BodyWindshield.IsHeatingOn, (IsHeatingOn != FALSE) ? TRUE : FALSE, &EastZoneWindshield_BodyWindshieldTx.Changed);
    *Result = result;
    EastZoneWindshield_LogCommand("BodyWindshield.SetIsHeatingOn", 1u, (sint32)IsHeatingOn, 0, result);
}

/** BodyWindshield.SetWipingMode (OperationInvokedEvent): Vehicle.Body.Windshield.{instance}.Wiping.Mode. */
FUNC(void, RTE_APPL_CODE) EastZoneWindshield_BodyWindshield_SetWipingMode(WipingModeType Mode, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Mode > WipingMode_RAIN_SENSOR)
    {
        result = CommandResult_OUT_OF_RANGE; /* not a VSS wiping mode */
    }
    else
    {
        Bcm_Set8(&EastZoneWindshield_BodyWindshield.Wiping.Mode, Mode, &EastZoneWindshield_BodyWindshieldTx.Changed);
    }
    *Result = result;
    EastZoneWindshield_LogCommand("BodyWindshield.SetWipingMode", 1u, (sint32)Mode, 0, result);
}

/** BodyWindshield.SetWipingIntensity (OperationInvokedEvent): Vehicle.Body.Windshield.{instance}.Wiping.Intensity. */
FUNC(void, RTE_APPL_CODE) EastZoneWindshield_BodyWindshield_SetWipingIntensity(uint8 Intensity, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_Set8(&EastZoneWindshield_BodyWindshield.Wiping.Intensity, Intensity, &EastZoneWindshield_BodyWindshieldTx.Changed);
    *Result = result;
    EastZoneWindshield_LogCommand("BodyWindshield.SetWipingIntensity", 1u, (sint32)Intensity, 0, result);
}

/** BodyWindshield.SetWiperSystemMode (OperationInvokedEvent): Vehicle.Body.Windshield.{instance}.Wiping.System.Mode. */
FUNC(void, RTE_APPL_CODE) EastZoneWindshield_BodyWindshield_SetWiperSystemMode(WiperSystemModeType Mode, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Mode > WiperSystemMode_EMERGENCY_STOP)
    {
        result = CommandResult_OUT_OF_RANGE; /* not a VSS wiper system mode */
    }
    else
    {
        Bcm_Set8(&EastZoneWindshield_BodyWindshield.Wiping.System.Mode, Mode, &EastZoneWindshield_BodyWindshieldTx.Changed);
        if (Mode != WiperSystemMode_WIPE)
        {
            /* the blade returns to its park position */
            EastZoneWindshield_BodyWindshield.Wiping.System.TargetPosition = 0.0f;
        }
    }
    *Result = result;
    EastZoneWindshield_LogCommand("BodyWindshield.SetWiperSystemMode", 1u, (sint32)Mode, 0, result);
}

/** BodyWindshield.SetWiperSystemFrequency (OperationInvokedEvent): Vehicle.Body.Windshield.{instance}.Wiping.System.Frequency. */
FUNC(void, RTE_APPL_CODE) EastZoneWindshield_BodyWindshield_SetWiperSystemFrequency(uint8 Frequency, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_Set8(&EastZoneWindshield_BodyWindshield.Wiping.System.Frequency, Frequency, &EastZoneWindshield_BodyWindshieldTx.Changed);
    *Result = result;
    EastZoneWindshield_LogCommand("BodyWindshield.SetWiperSystemFrequency", 1u, (sint32)Frequency, 0, result);
}

/** BodyWindshield.SetWiperSystemTargetPosition (OperationInvokedEvent): Vehicle.Body.Windshield.{instance}.Wiping.System.TargetPosition. */
FUNC(void, RTE_APPL_CODE) EastZoneWindshield_BodyWindshield_SetWiperSystemTargetPosition(float32 TargetPosition, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    /* the blade travels between 0 and 90 degrees; a target beyond is taken to the nearest end */
    EastZoneWindshield_BodyWindshield.Wiping.System.TargetPosition = (TargetPosition < 0.0f) ? 0.0f : ((TargetPosition > 90.0f) ? 90.0f : TargetPosition);
    EastZoneWindshield_BodyWindshieldTx.Changed = TRUE;
    *Result = result;
    EastZoneWindshield_LogCommand("BodyWindshield.SetWiperSystemTargetPosition", 1u, (sint32)TargetPosition, 0, result);
}

/** BodyWindshield.SetWiperSystemActualPosition (OperationInvokedEvent): Vehicle.Body.Windshield.{instance}.Wiping.System.ActualPosition. */
FUNC(void, RTE_APPL_CODE) EastZoneWindshield_BodyWindshield_SetWiperSystemActualPosition(float32 ActualPosition, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    /* the blade angle is calibrated to the given value, taken into the travel 0..90 degrees */
    EastZoneWindshield_BladeAngle = (ActualPosition < 0.0f) ? 0.0f : ((ActualPosition > 90.0f) ? 90.0f : ActualPosition);
    EastZoneWindshield_BodyWindshieldTx.Changed = TRUE;
    *Result = result;
    EastZoneWindshield_LogCommand("BodyWindshield.SetWiperSystemActualPosition", 1u, (sint32)ActualPosition, 0, result);
}

#define EastZoneWindshield_STOP_SEC_CODE
#include "EastZoneWindshield_MemMap.h"
