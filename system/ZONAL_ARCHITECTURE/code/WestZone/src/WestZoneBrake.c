/* WestZoneBrake.c - BrakeSystem of the WestZone (left side of the vehicle (driver side)), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 1) of the service BrakeSystem,
 * which the RTE carries over SOME/IP to the Vehicle Computer: brake system BrakeControl on WestZoneCan.
 * its status goes out through the port BrakeSystemStatus (sender-receiver); each operation of its port BrakeSystemCommand (client-server) is served by its own runnable.
 * WestZoneBrake_Main (10 ms) reads the CAN frames of its edge ECU into the status and writes the commands into CAN frames, writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "WBCM", context "BRKS").
 *
 * Software requirements: zone.status, zone.commands, zone.can, zone.log.
 */
#include "WestZoneBrake.h"
#include "Rte_WestZoneBrake.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static BrakeSystemStatus WestZoneBrake_BrakeSystem;
static Bcm_TxType WestZoneBrake_BrakeSystemTx;
/* the driver assistance functions the Vehicle Computer enables, sent to the brake control every 20 ms */
static boolean WestZoneBrake_AbsEnable;
static boolean WestZoneBrake_EscEnable;
static boolean WestZoneBrake_TcsEnable;

#define WestZoneBrake_START_SEC_CODE
#include "WestZoneBrake_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *WestZoneBrake_ResultText(CommandResultType result)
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
static void WestZoneBrake_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void WestZoneBrake_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void WestZoneBrake_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    WestZoneBrake_AddText(&args, text);
    WestZoneBrake_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void WestZoneBrake_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    WestZoneBrake_AddText(&args, "CMD");
    WestZoneBrake_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    WestZoneBrake_AddText(&args, WestZoneBrake_ResultText(result));
    WestZoneBrake_Send(&args, buffer);
}

/* ---- helpers --------------------------------------------------------------------------------------- */

/** A float32 rounded to the nearest uint8, held inside its range. */
static uint8 Bcm_ToU8(float32 value)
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
static void WestZoneBrake_Simulate(void)
{
    (void)Rte_Write_BrkCommand_AbsEnable(WestZoneBrake_AbsEnable);
    (void)Rte_Write_BrkCommand_EscEnable(WestZoneBrake_EscEnable);
    (void)Rte_Write_BrkCommand_TcsEnable(WestZoneBrake_TcsEnable);
}

/** zone.can: takes the CAN frames of the edge ECU into the status members (a measured value goes out with the next status write, a changed discrete member marks the status changed). */
static void WestZoneBrake_Report(void)
{
    uint16 BrkWheelSpeed_VehicleSpeed = 0;
    uint16 BrkWheelSpeed_WheelSpeedFrontLeft = 0;
    uint16 BrkWheelSpeed_WheelSpeedFrontRight = 0;
    uint16 BrkWheelSpeed_WheelSpeedRearLeft = 0;
    uint16 BrkWheelSpeed_WheelSpeedRearRight = 0;
    uint8 BrkPedal_PedalPosition = 0;
    uint16 BrkPedal_MasterCylinderPressure = 0;
    boolean BrkPedal_EmergencyBraking = 0;
    boolean BrkStability_AbsEnabled = 0;
    boolean BrkStability_AbsEngaged = 0;
    boolean BrkStability_AbsError = 0;
    boolean BrkStability_EscEnabled = 0;
    boolean BrkStability_EscEngaged = 0;
    boolean BrkStability_EscError = 0;
    boolean BrkStability_TcsEnabled = 0;
    boolean BrkStability_TcsEngaged = 0;
    boolean BrkStability_TcsError = 0;

    (void)Rte_Read_BrkWheelSpeed_VehicleSpeed(&BrkWheelSpeed_VehicleSpeed);
    (void)Rte_Read_BrkWheelSpeed_WheelSpeedFrontLeft(&BrkWheelSpeed_WheelSpeedFrontLeft);
    (void)Rte_Read_BrkWheelSpeed_WheelSpeedFrontRight(&BrkWheelSpeed_WheelSpeedFrontRight);
    (void)Rte_Read_BrkWheelSpeed_WheelSpeedRearLeft(&BrkWheelSpeed_WheelSpeedRearLeft);
    (void)Rte_Read_BrkWheelSpeed_WheelSpeedRearRight(&BrkWheelSpeed_WheelSpeedRearRight);
    (void)Rte_Read_BrkPedal_PedalPosition(&BrkPedal_PedalPosition);
    (void)Rte_Read_BrkPedal_MasterCylinderPressure(&BrkPedal_MasterCylinderPressure);
    (void)Rte_Read_BrkPedal_EmergencyBraking(&BrkPedal_EmergencyBraking);
    (void)Rte_Read_BrkStability_AbsEnabled(&BrkStability_AbsEnabled);
    (void)Rte_Read_BrkStability_AbsEngaged(&BrkStability_AbsEngaged);
    (void)Rte_Read_BrkStability_AbsError(&BrkStability_AbsError);
    (void)Rte_Read_BrkStability_EscEnabled(&BrkStability_EscEnabled);
    (void)Rte_Read_BrkStability_EscEngaged(&BrkStability_EscEngaged);
    (void)Rte_Read_BrkStability_EscError(&BrkStability_EscError);
    (void)Rte_Read_BrkStability_TcsEnabled(&BrkStability_TcsEnabled);
    (void)Rte_Read_BrkStability_TcsEngaged(&BrkStability_TcsEngaged);
    (void)Rte_Read_BrkStability_TcsError(&BrkStability_TcsError);
    WestZoneBrake_BrakeSystem.VehicleSpeed = ((float32)BrkWheelSpeed_VehicleSpeed * 0.01f);
    WestZoneBrake_BrakeSystem.WheelSpeed.FrontLeft = ((float32)BrkWheelSpeed_WheelSpeedFrontLeft * 0.01f);
    WestZoneBrake_BrakeSystem.WheelSpeed.FrontRight = ((float32)BrkWheelSpeed_WheelSpeedFrontRight * 0.01f);
    WestZoneBrake_BrakeSystem.WheelSpeed.RearLeft = ((float32)BrkWheelSpeed_WheelSpeedRearLeft * 0.01f);
    WestZoneBrake_BrakeSystem.WheelSpeed.RearRight = ((float32)BrkWheelSpeed_WheelSpeedRearRight * 0.01f);
    Bcm_Set8(&WestZoneBrake_BrakeSystem.PedalPosition, Bcm_ToU8((float32)BrkPedal_PedalPosition), &WestZoneBrake_BrakeSystemTx.Changed);
    Bcm_SetBool(&WestZoneBrake_BrakeSystem.IsDriverEmergencyBrakingDetected, BrkPedal_EmergencyBraking, &WestZoneBrake_BrakeSystemTx.Changed);
    WestZoneBrake_BrakeSystem.MasterCylinderPressure = ((float32)BrkPedal_MasterCylinderPressure * 0.1f);
    Bcm_SetBool(&WestZoneBrake_BrakeSystem.Abs.IsEnabled, BrkStability_AbsEnabled, &WestZoneBrake_BrakeSystemTx.Changed);
    Bcm_SetBool(&WestZoneBrake_BrakeSystem.Abs.IsEngaged, BrkStability_AbsEngaged, &WestZoneBrake_BrakeSystemTx.Changed);
    Bcm_SetBool(&WestZoneBrake_BrakeSystem.Abs.IsError, BrkStability_AbsError, &WestZoneBrake_BrakeSystemTx.Changed);
    Bcm_SetBool(&WestZoneBrake_BrakeSystem.Esc.IsEnabled, BrkStability_EscEnabled, &WestZoneBrake_BrakeSystemTx.Changed);
    Bcm_SetBool(&WestZoneBrake_BrakeSystem.Esc.IsEngaged, BrkStability_EscEngaged, &WestZoneBrake_BrakeSystemTx.Changed);
    Bcm_SetBool(&WestZoneBrake_BrakeSystem.Esc.IsError, BrkStability_EscError, &WestZoneBrake_BrakeSystemTx.Changed);
    Bcm_SetBool(&WestZoneBrake_BrakeSystem.Tcs.IsEnabled, BrkStability_TcsEnabled, &WestZoneBrake_BrakeSystemTx.Changed);
    Bcm_SetBool(&WestZoneBrake_BrakeSystem.Tcs.IsEngaged, BrkStability_TcsEngaged, &WestZoneBrake_BrakeSystemTx.Changed);
    Bcm_SetBool(&WestZoneBrake_BrakeSystem.Tcs.IsError, BrkStability_TcsError, &WestZoneBrake_BrakeSystemTx.Changed);
}

/** zone.status: writes the status when it changed or is due. */
static void WestZoneBrake_WriteStatus(void)
{
    if (Bcm_TxDue(&WestZoneBrake_BrakeSystemTx) != FALSE)
    {
        (void)Rte_Write_BrakeSystemStatus_Status(WestZoneBrake_BrakeSystem);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** WestZoneBrake_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) WestZoneBrake_Init(void)
{
    /* BrakeSystem */
    WestZoneBrake_AbsEnable = TRUE;
    WestZoneBrake_EscEnable = TRUE;
    WestZoneBrake_TcsEnable = TRUE;
    WestZoneBrake_BrakeSystemTx.Changed = TRUE;
    WestZoneBrake_Log("WestZoneBrake started: BrakeSystem of the WestZone, SOME/IP instance id 1");
}

/** WestZoneBrake_Main (TimingEvent 10 ms): the CAN frames of its edge ECU, the status. */
FUNC(void, RTE_APPL_CODE) WestZoneBrake_Main(void)
{
    WestZoneBrake_Simulate();
    WestZoneBrake_Report();
    WestZoneBrake_WriteStatus();
}

/* ---- BrakeSystem: the server runnables of BrakeSystemCommand ---- */

/** BrakeSystem.SetAbsIsEnabled (OperationInvokedEvent): Vehicle.ADAS.ABS.IsEnabled. */
FUNC(void, RTE_APPL_CODE) WestZoneBrake_BrakeSystem_SetAbsIsEnabled(boolean IsEnabled, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    WestZoneBrake_AbsEnable = (IsEnabled != FALSE) ? TRUE : FALSE;
    *Result = result;
    WestZoneBrake_LogCommand("BrakeSystem.SetAbsIsEnabled", 1u, (sint32)IsEnabled, 0, result);
}

/** BrakeSystem.SetEscIsEnabled (OperationInvokedEvent): Vehicle.ADAS.ESC.IsEnabled. */
FUNC(void, RTE_APPL_CODE) WestZoneBrake_BrakeSystem_SetEscIsEnabled(boolean IsEnabled, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    WestZoneBrake_EscEnable = (IsEnabled != FALSE) ? TRUE : FALSE;
    *Result = result;
    WestZoneBrake_LogCommand("BrakeSystem.SetEscIsEnabled", 1u, (sint32)IsEnabled, 0, result);
}

/** BrakeSystem.SetTcsIsEnabled (OperationInvokedEvent): Vehicle.ADAS.TCS.IsEnabled. */
FUNC(void, RTE_APPL_CODE) WestZoneBrake_BrakeSystem_SetTcsIsEnabled(boolean IsEnabled, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    WestZoneBrake_TcsEnable = (IsEnabled != FALSE) ? TRUE : FALSE;
    *Result = result;
    WestZoneBrake_LogCommand("BrakeSystem.SetTcsIsEnabled", 1u, (sint32)IsEnabled, 0, result);
}

#define WestZoneBrake_STOP_SEC_CODE
#include "WestZoneBrake_MemMap.h"
