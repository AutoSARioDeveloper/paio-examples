/* EastZoneCharging.c - BatteryCharging of the EastZone (right side of the vehicle (passenger side)), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 2) of the service BatteryCharging,
 * which the RTE carries over SOME/IP to the Vehicle Computer: rear right charging port and DC charging ChargeControl on EastZoneCan.
 * its status goes out through the port BatteryChargingStatus (sender-receiver); each operation of its port BatteryChargingCommand (client-server) is served by its own runnable.
 * EastZoneCharging_Main (10 ms) reads the CAN frames of its edge ECU into the status and writes the commands into CAN frames, writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "EBCM", context "CHRG").
 *
 * Software requirements: zone.status, zone.commands, zone.can, zone.log.
 */
#include "EastZoneCharging.h"
#include "Rte_EastZoneCharging.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static BatteryChargingStatus EastZoneCharging_BatteryCharging;
static Bcm_TxType EastZoneCharging_BatteryChargingTx;
/* the commands of the Vehicle Computer, sent to the charge control every 10 ms */
static boolean EastZoneCharging_FlapOpenRequest;
static boolean EastZoneCharging_CableLockRequest;
static boolean EastZoneCharging_ChargeRequest;
static uint8 EastZoneCharging_ChargeLimit;

#define EastZoneCharging_START_SEC_CODE
#include "EastZoneCharging_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *EastZoneCharging_ResultText(CommandResultType result)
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
static void EastZoneCharging_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void EastZoneCharging_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void EastZoneCharging_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZoneCharging_AddText(&args, text);
    EastZoneCharging_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void EastZoneCharging_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZoneCharging_AddText(&args, "CMD");
    EastZoneCharging_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    EastZoneCharging_AddText(&args, EastZoneCharging_ResultText(result));
    EastZoneCharging_Send(&args, buffer);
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
static void EastZoneCharging_Simulate(void)
{
    (void)Rte_Write_ChgPortCommand_FlapOpenRequest(EastZoneCharging_FlapOpenRequest);
    (void)Rte_Write_ChgPortCommand_CableLockRequest(EastZoneCharging_CableLockRequest);
    (void)Rte_Write_ChgSessionCommand_ChargeRequest(EastZoneCharging_ChargeRequest);
    (void)Rte_Write_ChgSessionCommand_ChargeLimit(EastZoneCharging_ChargeLimit);
}

/** zone.can: takes the CAN frames of the edge ECU into the status members (a measured value goes out with the next status write, a changed discrete member marks the status changed). */
static void EastZoneCharging_Report(void)
{
    boolean ChgPort_FlapOpen = 0;
    boolean ChgPort_CableConnected = 0;
    boolean ChgPort_CableLocked = 0;
    uint8 ChgSession_Indicator = 0;
    boolean ChgSession_Charging = 0;
    uint16 ChgSession_ChargeCurrent = 0;
    uint16 ChgSession_ChargeVoltage = 0;
    uint16 ChgSession_StationMaxCurrent = 0;
    uint16 ChgSession_TimeToComplete = 0;
    uint8 ChgSession_ChargeLimit = 0;

    (void)Rte_Read_ChgPort_FlapOpen(&ChgPort_FlapOpen);
    (void)Rte_Read_ChgPort_CableConnected(&ChgPort_CableConnected);
    (void)Rte_Read_ChgPort_CableLocked(&ChgPort_CableLocked);
    (void)Rte_Read_ChgSession_Indicator(&ChgSession_Indicator);
    (void)Rte_Read_ChgSession_Charging(&ChgSession_Charging);
    (void)Rte_Read_ChgSession_ChargeCurrent(&ChgSession_ChargeCurrent);
    (void)Rte_Read_ChgSession_ChargeVoltage(&ChgSession_ChargeVoltage);
    (void)Rte_Read_ChgSession_StationMaxCurrent(&ChgSession_StationMaxCurrent);
    (void)Rte_Read_ChgSession_TimeToComplete(&ChgSession_TimeToComplete);
    (void)Rte_Read_ChgSession_ChargeLimit(&ChgSession_ChargeLimit);
    Bcm_SetBool(&EastZoneCharging_BatteryCharging.Port.IsFlapOpen, ChgPort_FlapOpen, &EastZoneCharging_BatteryChargingTx.Changed);
    Bcm_SetBool(&EastZoneCharging_BatteryCharging.Port.IsChargingCableConnected, ChgPort_CableConnected, &EastZoneCharging_BatteryChargingTx.Changed);
    Bcm_SetBool(&EastZoneCharging_BatteryCharging.Port.IsChargingCableLocked, ChgPort_CableLocked, &EastZoneCharging_BatteryChargingTx.Changed);
    Bcm_Set8(&EastZoneCharging_BatteryCharging.Indicator, ChgSession_Indicator, &EastZoneCharging_BatteryChargingTx.Changed);
    Bcm_SetBool(&EastZoneCharging_BatteryCharging.IsCharging, ChgSession_Charging, &EastZoneCharging_BatteryChargingTx.Changed);
    Bcm_Set8(&EastZoneCharging_BatteryCharging.ChargeLimit, ChgSession_ChargeLimit, &EastZoneCharging_BatteryChargingTx.Changed);
    EastZoneCharging_BatteryCharging.ChargeCurrentDc = ((float32)ChgSession_ChargeCurrent * 0.1f);
    EastZoneCharging_BatteryCharging.ChargeVoltageDc = ((float32)ChgSession_ChargeVoltage * 0.1f);
    EastZoneCharging_BatteryCharging.MaximumChargingCurrentDc = ((float32)ChgSession_StationMaxCurrent * 0.1f);
    EastZoneCharging_BatteryCharging.TimeToComplete = (uint32)ChgSession_TimeToComplete;
}

/** zone.status: writes the status when it changed or is due. */
static void EastZoneCharging_WriteStatus(void)
{
    if (Bcm_TxDue(&EastZoneCharging_BatteryChargingTx) != FALSE)
    {
        (void)Rte_Write_BatteryChargingStatus_Status(EastZoneCharging_BatteryCharging);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** EastZoneCharging_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) EastZoneCharging_Init(void)
{
    /* BatteryCharging */
    EastZoneCharging_FlapOpenRequest = FALSE;
    EastZoneCharging_CableLockRequest = FALSE;
    EastZoneCharging_ChargeRequest = FALSE;
    EastZoneCharging_ChargeLimit = 80u;
    EastZoneCharging_BatteryCharging.ChargeLimit = 80u;
    EastZoneCharging_BatteryChargingTx.Changed = TRUE;
    EastZoneCharging_Log("EastZoneCharging started: BatteryCharging of the EastZone, SOME/IP instance id 2");
}

/** EastZoneCharging_Main (TimingEvent 10 ms): the CAN frames of its edge ECU, the status. */
FUNC(void, RTE_APPL_CODE) EastZoneCharging_Main(void)
{
    EastZoneCharging_Simulate();
    EastZoneCharging_Report();
    EastZoneCharging_WriteStatus();
}

/* ---- BatteryCharging: the server runnables of BatteryChargingCommand ---- */

/** BatteryCharging.SetStartStopCharging (OperationInvokedEvent): Vehicle.Powertrain.TractionBattery.Charging.StartStopCharging. */
FUNC(void, RTE_APPL_CODE) EastZoneCharging_BatteryCharging_SetStartStopCharging(StartStopChargingType StartStop, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (StartStop > StartStopCharging_STOP)
    {
        result = CommandResult_OUT_OF_RANGE; /* START or STOP */
    }
    else if ((StartStop == StartStopCharging_START) && (EastZoneCharging_BatteryCharging.Port.IsChargingCableLocked == FALSE))
    {
        result = CommandResult_REJECTED; /* a session starts with the cable locked */
    }
    else
    {
        EastZoneCharging_ChargeRequest = (StartStop == StartStopCharging_START) ? TRUE : FALSE;
    }
    *Result = result;
    EastZoneCharging_LogCommand("BatteryCharging.SetStartStopCharging", 1u, (sint32)StartStop, 0, result);
}

/** BatteryCharging.SetChargeLimit (OperationInvokedEvent): Vehicle.Powertrain.TractionBattery.Charging.ChargeLimit. */
FUNC(void, RTE_APPL_CODE) EastZoneCharging_BatteryCharging_SetChargeLimit(uint8 ChargeLimit, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (ChargeLimit > 100u)
    {
        result = CommandResult_OUT_OF_RANGE; /* VSS range 0..100 % */
    }
    else
    {
        EastZoneCharging_ChargeLimit = ChargeLimit;
    }
    *Result = result;
    EastZoneCharging_LogCommand("BatteryCharging.SetChargeLimit", 1u, (sint32)ChargeLimit, 0, result);
}

/** BatteryCharging.SetIsFlapOpen (OperationInvokedEvent): Vehicle.Powertrain.TractionBattery.Charging.ChargingPort.RearRight.IsFlapOpen. */
FUNC(void, RTE_APPL_CODE) EastZoneCharging_BatteryCharging_SetIsFlapOpen(boolean IsFlapOpen, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if ((IsFlapOpen == FALSE) && (EastZoneCharging_BatteryCharging.Port.IsChargingCableConnected != FALSE))
    {
        result = CommandResult_REJECTED; /* the flap does not close on a plugged cable */
    }
    else
    {
        EastZoneCharging_FlapOpenRequest = (IsFlapOpen != FALSE) ? TRUE : FALSE;
    }
    *Result = result;
    EastZoneCharging_LogCommand("BatteryCharging.SetIsFlapOpen", 1u, (sint32)IsFlapOpen, 0, result);
}

/** BatteryCharging.SetIsChargingCableLocked (OperationInvokedEvent): Vehicle.Powertrain.TractionBattery.Charging.ChargingPort.RearRight.IsChargingCableLocked. */
FUNC(void, RTE_APPL_CODE) EastZoneCharging_BatteryCharging_SetIsChargingCableLocked(boolean IsChargingCableLocked, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if ((IsChargingCableLocked != FALSE) && (EastZoneCharging_BatteryCharging.Port.IsChargingCableConnected == FALSE))
    {
        result = CommandResult_REJECTED; /* no cable to lock */
    }
    else if ((IsChargingCableLocked == FALSE) && (EastZoneCharging_BatteryCharging.IsCharging != FALSE))
    {
        result = CommandResult_REJECTED; /* the cable stays locked while charging */
    }
    else
    {
        EastZoneCharging_CableLockRequest = (IsChargingCableLocked != FALSE) ? TRUE : FALSE;
    }
    *Result = result;
    EastZoneCharging_LogCommand("BatteryCharging.SetIsChargingCableLocked", 1u, (sint32)IsChargingCableLocked, 0, result);
}

#define EastZoneCharging_STOP_SEC_CODE
#include "EastZoneCharging_MemMap.h"
