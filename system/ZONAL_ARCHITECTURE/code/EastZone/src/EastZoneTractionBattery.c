/* EastZoneTractionBattery.c - TractionBattery of the EastZone (right side of the vehicle (passenger side)), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 2) of the service TractionBattery,
 * which the RTE carries over SOME/IP to the Vehicle Computer: traction battery BatteryManagement on EastZoneCan.
 * its status goes out through the port TractionBatteryStatus (sender-receiver); each operation of its port TractionBatteryCommand (client-server) is served by its own runnable.
 * EastZoneTractionBattery_Main (10 ms) reads the CAN frames of its edge ECU into the status and writes the commands into CAN frames, writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "EBCM", context "TBAT").
 *
 * Software requirements: zone.status, zone.commands, zone.can, zone.log.
 */
#include "EastZoneTractionBattery.h"
#include "Rte_EastZoneTractionBattery.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static TractionBatteryStatus EastZoneTractionBattery_TractionBattery;
static Bcm_TxType EastZoneTractionBattery_TractionBatteryTx;
/* the high voltage request of the Vehicle Computer, sent to the battery management every 10 ms */
static boolean EastZoneTractionBattery_HighVoltageRequest;

#define EastZoneTractionBattery_START_SEC_CODE
#include "EastZoneTractionBattery_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *EastZoneTractionBattery_ResultText(CommandResultType result)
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
static void EastZoneTractionBattery_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void EastZoneTractionBattery_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void EastZoneTractionBattery_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZoneTractionBattery_AddText(&args, text);
    EastZoneTractionBattery_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void EastZoneTractionBattery_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZoneTractionBattery_AddText(&args, "CMD");
    EastZoneTractionBattery_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    EastZoneTractionBattery_AddText(&args, EastZoneTractionBattery_ResultText(result));
    EastZoneTractionBattery_Send(&args, buffer);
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
static void EastZoneTractionBattery_Simulate(void)
{
    (void)Rte_Write_BmsCommand_HighVoltageRequest(EastZoneTractionBattery_HighVoltageRequest);
}

/** zone.can: takes the CAN frames of the edge ECU into the status members (a measured value goes out with the next status write, a changed discrete member marks the status changed). */
static void EastZoneTractionBattery_Report(void)
{
    uint8 BmsHv_HighVoltageStatus = 0;
    boolean BmsHv_PositiveContactorClosed = 0;
    boolean BmsHv_NegativeContactorClosed = 0;
    boolean BmsHv_PrechargeContactorClosed = 0;
    uint16 BmsHv_DcLinkVoltage = 0;
    uint16 BmsPack_StateOfCharge = 0;
    uint16 BmsPack_StateOfChargeDisplayed = 0;
    uint8 BmsPack_StateOfHealth = 0;
    uint16 BmsPack_PackVoltage = 0;
    sint16 BmsPack_PackCurrent = 0;
    uint16 BmsPack_MaxChargePower = 0;
    uint16 BmsPack_MaxDischargePower = 0;
    uint16 BmsPack_MaxChargeCurrent = 0;
    uint16 BmsPack_MaxChargeVoltage = 0;
    boolean BmsPack_ChargeAllowed = 0;
    uint16 BmsCell_CellVoltageMin = 0;
    uint16 BmsCell_CellVoltageMax = 0;
    uint8 BmsCell_CellIdMin = 0;
    uint8 BmsCell_CellIdMax = 0;
    uint8 BmsCell_TemperatureMin = 0;
    uint8 BmsCell_TemperatureMax = 0;
    uint8 BmsCell_TemperatureAverage = 0;

    (void)Rte_Read_BmsHv_HighVoltageStatus(&BmsHv_HighVoltageStatus);
    (void)Rte_Read_BmsHv_PositiveContactorClosed(&BmsHv_PositiveContactorClosed);
    (void)Rte_Read_BmsHv_NegativeContactorClosed(&BmsHv_NegativeContactorClosed);
    (void)Rte_Read_BmsHv_PrechargeContactorClosed(&BmsHv_PrechargeContactorClosed);
    (void)Rte_Read_BmsHv_DcLinkVoltage(&BmsHv_DcLinkVoltage);
    (void)Rte_Read_BmsPack_StateOfCharge(&BmsPack_StateOfCharge);
    (void)Rte_Read_BmsPack_StateOfChargeDisplayed(&BmsPack_StateOfChargeDisplayed);
    (void)Rte_Read_BmsPack_StateOfHealth(&BmsPack_StateOfHealth);
    (void)Rte_Read_BmsPack_PackVoltage(&BmsPack_PackVoltage);
    (void)Rte_Read_BmsPack_PackCurrent(&BmsPack_PackCurrent);
    (void)Rte_Read_BmsPack_MaxChargePower(&BmsPack_MaxChargePower);
    (void)Rte_Read_BmsPack_MaxDischargePower(&BmsPack_MaxDischargePower);
    (void)Rte_Read_BmsPack_MaxChargeCurrent(&BmsPack_MaxChargeCurrent);
    (void)Rte_Read_BmsPack_MaxChargeVoltage(&BmsPack_MaxChargeVoltage);
    (void)Rte_Read_BmsPack_ChargeAllowed(&BmsPack_ChargeAllowed);
    (void)Rte_Read_BmsCell_CellVoltageMin(&BmsCell_CellVoltageMin);
    (void)Rte_Read_BmsCell_CellVoltageMax(&BmsCell_CellVoltageMax);
    (void)Rte_Read_BmsCell_CellIdMin(&BmsCell_CellIdMin);
    (void)Rte_Read_BmsCell_CellIdMax(&BmsCell_CellIdMax);
    (void)Rte_Read_BmsCell_TemperatureMin(&BmsCell_TemperatureMin);
    (void)Rte_Read_BmsCell_TemperatureMax(&BmsCell_TemperatureMax);
    (void)Rte_Read_BmsCell_TemperatureAverage(&BmsCell_TemperatureAverage);
    Bcm_Set8(&EastZoneTractionBattery_TractionBattery.HighVoltageStatus, BmsHv_HighVoltageStatus, &EastZoneTractionBattery_TractionBatteryTx.Changed);
    Bcm_SetBool(&EastZoneTractionBattery_TractionBattery.IsPowerConnected, BmsHv_PositiveContactorClosed, &EastZoneTractionBattery_TractionBatteryTx.Changed);
    Bcm_SetBool(&EastZoneTractionBattery_TractionBattery.IsGroundConnected, BmsHv_NegativeContactorClosed, &EastZoneTractionBattery_TractionBatteryTx.Changed);
    EastZoneTractionBattery_TractionBattery.StateOfCharge = ((float32)BmsPack_StateOfCharge * 0.01f);
    EastZoneTractionBattery_TractionBattery.StateOfChargeDisplayed = ((float32)BmsPack_StateOfChargeDisplayed * 0.01f);
    EastZoneTractionBattery_TractionBattery.StateOfHealth = ((float32)BmsPack_StateOfHealth * 0.5f);
    EastZoneTractionBattery_TractionBattery.CurrentVoltage = ((float32)BmsPack_PackVoltage * 0.1f);
    EastZoneTractionBattery_TractionBattery.CurrentCurrent = ((float32)BmsPack_PackCurrent * 0.1f);
    EastZoneTractionBattery_TractionBattery.CurrentPower = EastZoneTractionBattery_TractionBattery.CurrentVoltage * EastZoneTractionBattery_TractionBattery.CurrentCurrent;
    EastZoneTractionBattery_TractionBattery.MaxChargePower = ((float32)BmsPack_MaxChargePower * 0.1f) * 1000.0f;
    EastZoneTractionBattery_TractionBattery.MaxDischargePower = ((float32)BmsPack_MaxDischargePower * 0.1f) * 1000.0f;
    EastZoneTractionBattery_TractionBattery.Temperature.Min = (((float32)BmsCell_TemperatureMin * 0.5f) - 40.0f);
    EastZoneTractionBattery_TractionBattery.Temperature.Max = (((float32)BmsCell_TemperatureMax * 0.5f) - 40.0f);
    EastZoneTractionBattery_TractionBattery.Temperature.Average = (((float32)BmsCell_TemperatureAverage * 0.5f) - 40.0f);
    EastZoneTractionBattery_TractionBattery.CellVoltage.Min = ((float32)BmsCell_CellVoltageMin * 0.001f);
    EastZoneTractionBattery_TractionBattery.CellVoltage.Max = ((float32)BmsCell_CellVoltageMax * 0.001f);
    EastZoneTractionBattery_TractionBattery.CellVoltage.IdMin = (uint16)BmsCell_CellIdMin;
    EastZoneTractionBattery_TractionBattery.CellVoltage.IdMax = (uint16)BmsCell_CellIdMax;
}

/** zone.status: writes the status when it changed or is due. */
static void EastZoneTractionBattery_WriteStatus(void)
{
    if (Bcm_TxDue(&EastZoneTractionBattery_TractionBatteryTx) != FALSE)
    {
        (void)Rte_Write_TractionBatteryStatus_Status(EastZoneTractionBattery_TractionBattery);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** EastZoneTractionBattery_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) EastZoneTractionBattery_Init(void)
{
    /* TractionBattery */
    EastZoneTractionBattery_HighVoltageRequest = FALSE;
    EastZoneTractionBattery_TractionBattery.HighVoltageStatus = HighVoltageStatus_INIT;
    EastZoneTractionBattery_TractionBatteryTx.Changed = TRUE;
    EastZoneTractionBattery_Log("EastZoneTractionBattery started: TractionBattery of the EastZone, SOME/IP instance id 2");
}

/** EastZoneTractionBattery_Main (TimingEvent 10 ms): the CAN frames of its edge ECU, the status. */
FUNC(void, RTE_APPL_CODE) EastZoneTractionBattery_Main(void)
{
    EastZoneTractionBattery_Simulate();
    EastZoneTractionBattery_Report();
    EastZoneTractionBattery_WriteStatus();
}

/* ---- TractionBattery: the server runnables of its getters ---- */

/** TractionBattery.SetHighVoltage (OperationInvokedEvent): EMS_PowerSupplier startHV / stopHV. */
FUNC(void, RTE_APPL_CODE) EastZoneTractionBattery_TractionBattery_SetHighVoltage(boolean IsOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    EastZoneTractionBattery_HighVoltageRequest = (IsOn != FALSE) ? TRUE : FALSE;
    *Result = result;
    EastZoneTractionBattery_LogCommand("TractionBattery.SetHighVoltage", 1u, (sint32)IsOn, 0, result);
}

/** TractionBattery.NominalVoltage getter (OperationInvokedEvent): Vehicle.Powertrain.TractionBattery.NominalVoltage. */
FUNC(void, RTE_APPL_CODE) EastZoneTractionBattery_TractionBattery_NominalVoltage_Get(P2VAR(uint16, AUTOMATIC, RTE_APPL_DATA) value)
{
    *value = 355u;
    EastZoneTractionBattery_Log("GET TractionBattery.NominalVoltage");
}

/** TractionBattery.GrossCapacity getter (OperationInvokedEvent): Vehicle.Powertrain.TractionBattery.GrossCapacity. */
FUNC(void, RTE_APPL_CODE) EastZoneTractionBattery_TractionBattery_GrossCapacity_Get(P2VAR(uint16, AUTOMATIC, RTE_APPL_DATA) value)
{
    *value = 82u;
    EastZoneTractionBattery_Log("GET TractionBattery.GrossCapacity");
}

/** TractionBattery.MaxVoltage getter (OperationInvokedEvent): Vehicle.Powertrain.TractionBattery.MaxVoltage. */
FUNC(void, RTE_APPL_CODE) EastZoneTractionBattery_TractionBattery_MaxVoltage_Get(P2VAR(uint16, AUTOMATIC, RTE_APPL_DATA) value)
{
    *value = 403u;
    EastZoneTractionBattery_Log("GET TractionBattery.MaxVoltage");
}

#define EastZoneTractionBattery_STOP_SEC_CODE
#include "EastZoneTractionBattery_MemMap.h"
