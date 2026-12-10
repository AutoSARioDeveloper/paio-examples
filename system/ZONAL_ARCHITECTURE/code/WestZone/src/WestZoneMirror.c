/* WestZoneMirror.c - BodyMirror of the WestZone (left side of the vehicle (driver side)), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 1) of the service BodyMirror,
 * which the RTE carries over SOME/IP to the Vehicle Computer: driver side mirror (left).
 * its status goes out through the port BodyMirrorStatus (sender-receiver); each operation of its port BodyMirrorCommand (client-server) is served by its own runnable.
 * WestZoneMirror_Main (10 ms) writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "WBCM", context "MIRR").
 *
 * Software requirements: zone.status, zone.commands, zone.log.
 */
#include "WestZoneMirror.h"
#include "Rte_WestZoneMirror.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static MirrorStatus WestZoneMirror_BodyMirror;
static Bcm_TxType WestZoneMirror_BodyMirrorTx;

#define WestZoneMirror_START_SEC_CODE
#include "WestZoneMirror_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *WestZoneMirror_ResultText(CommandResultType result)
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
static void WestZoneMirror_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void WestZoneMirror_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void WestZoneMirror_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    WestZoneMirror_AddText(&args, text);
    WestZoneMirror_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void WestZoneMirror_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    WestZoneMirror_AddText(&args, "CMD");
    WestZoneMirror_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    WestZoneMirror_AddText(&args, WestZoneMirror_ResultText(result));
    WestZoneMirror_Send(&args, buffer);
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

/** Sets a signed 8-bit status member and marks its status changed. */
static void Bcm_SetS8(sint8 *member, sint8 value, boolean *changed)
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
static void WestZoneMirror_WriteStatus(void)
{
    if (Bcm_TxDue(&WestZoneMirror_BodyMirrorTx) != FALSE)
    {
        (void)Rte_Write_BodyMirrorStatus_Status(WestZoneMirror_BodyMirror);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** WestZoneMirror_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) WestZoneMirror_Init(void)
{
    WestZoneMirror_BodyMirrorTx.Changed = TRUE;
    WestZoneMirror_Log("WestZoneMirror started: BodyMirror of the WestZone, SOME/IP instance id 1");
}

/** WestZoneMirror_Main (TimingEvent 10 ms): the status. */
FUNC(void, RTE_APPL_CODE) WestZoneMirror_Main(void)
{
    WestZoneMirror_WriteStatus();
}

/* ---- BodyMirror: the server runnables of BodyMirrorCommand ---- */

/** BodyMirror.SetTilt (OperationInvokedEvent): Vehicle.Body.Mirrors.{side}.Tilt. */
FUNC(void, RTE_APPL_CODE) WestZoneMirror_BodyMirror_SetTilt(sint8 Tilt, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if ((Tilt < -100) || (Tilt > 100))
    {
        result = CommandResult_OUT_OF_RANGE; /* VSS range -100..100 % */
    }
    else
    {
        Bcm_SetS8(&WestZoneMirror_BodyMirror.Tilt, Tilt, &WestZoneMirror_BodyMirrorTx.Changed);
    }
    *Result = result;
    WestZoneMirror_LogCommand("BodyMirror.SetTilt", 1u, (sint32)Tilt, 0, result);
}

/** BodyMirror.SetYaw (OperationInvokedEvent): Vehicle.Body.Mirrors.{side}.Yaw. */
FUNC(void, RTE_APPL_CODE) WestZoneMirror_BodyMirror_SetYaw(sint8 Yaw, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if ((Yaw < -100) || (Yaw > 100))
    {
        result = CommandResult_OUT_OF_RANGE; /* VSS range -100..100 % */
    }
    else
    {
        Bcm_SetS8(&WestZoneMirror_BodyMirror.Yaw, Yaw, &WestZoneMirror_BodyMirrorTx.Changed);
    }
    *Result = result;
    WestZoneMirror_LogCommand("BodyMirror.SetYaw", 1u, (sint32)Yaw, 0, result);
}

/** BodyMirror.SetIsHeatingOn (OperationInvokedEvent): Vehicle.Body.Mirrors.{side}.IsHeatingOn. */
FUNC(void, RTE_APPL_CODE) WestZoneMirror_BodyMirror_SetIsHeatingOn(boolean IsHeatingOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_SetBool(&WestZoneMirror_BodyMirror.IsHeatingOn, (IsHeatingOn != FALSE) ? TRUE : FALSE, &WestZoneMirror_BodyMirrorTx.Changed);
    *Result = result;
    WestZoneMirror_LogCommand("BodyMirror.SetIsHeatingOn", 1u, (sint32)IsHeatingOn, 0, result);
}

/** BodyMirror.SetIsLocked (OperationInvokedEvent): Vehicle.Body.Mirrors.{side}.IsLocked. */
FUNC(void, RTE_APPL_CODE) WestZoneMirror_BodyMirror_SetIsLocked(boolean IsLocked, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_SetBool(&WestZoneMirror_BodyMirror.IsLocked, (IsLocked != FALSE) ? TRUE : FALSE, &WestZoneMirror_BodyMirrorTx.Changed);
    *Result = result;
    WestZoneMirror_LogCommand("BodyMirror.SetIsLocked", 1u, (sint32)IsLocked, 0, result);
}

/** BodyMirror.SetIsFolded (OperationInvokedEvent): Vehicle.Body.Mirrors.{side}.IsFolded. */
FUNC(void, RTE_APPL_CODE) WestZoneMirror_BodyMirror_SetIsFolded(boolean IsFolded, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_SetBool(&WestZoneMirror_BodyMirror.IsFolded, (IsFolded != FALSE) ? TRUE : FALSE, &WestZoneMirror_BodyMirrorTx.Changed);
    *Result = result;
    WestZoneMirror_LogCommand("BodyMirror.SetIsFolded", 1u, (sint32)IsFolded, 0, result);
}

#define WestZoneMirror_STOP_SEC_CODE
#include "WestZoneMirror_MemMap.h"
