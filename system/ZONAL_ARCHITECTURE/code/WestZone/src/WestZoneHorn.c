/* WestZoneHorn.c - BodyHorn of the WestZone (left side of the vehicle (driver side)), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 1) of the service BodyHorn,
 * which the RTE carries over SOME/IP to the Vehicle Computer: horn.
 * its status goes out through the port BodyHornStatus (sender-receiver); each operation of its port BodyHornCommand (client-server) is served by its own runnable.
 * WestZoneHorn_Main (10 ms) writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "WBCM", context "HORN").
 *
 * Software requirements: zone.status, zone.commands, zone.log.
 */
#include "WestZoneHorn.h"
#include "Rte_WestZoneHorn.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static HornStatus WestZoneHorn_BodyHorn;
static Bcm_TxType WestZoneHorn_BodyHornTx;

#define WestZoneHorn_START_SEC_CODE
#include "WestZoneHorn_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *WestZoneHorn_ResultText(CommandResultType result)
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
static void WestZoneHorn_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void WestZoneHorn_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void WestZoneHorn_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    WestZoneHorn_AddText(&args, text);
    WestZoneHorn_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void WestZoneHorn_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    WestZoneHorn_AddText(&args, "CMD");
    WestZoneHorn_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    WestZoneHorn_AddText(&args, WestZoneHorn_ResultText(result));
    WestZoneHorn_Send(&args, buffer);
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
static void WestZoneHorn_WriteStatus(void)
{
    if (Bcm_TxDue(&WestZoneHorn_BodyHornTx) != FALSE)
    {
        (void)Rte_Write_BodyHornStatus_Status(WestZoneHorn_BodyHorn);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** WestZoneHorn_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) WestZoneHorn_Init(void)
{
    WestZoneHorn_BodyHornTx.Changed = TRUE;
    WestZoneHorn_Log("WestZoneHorn started: BodyHorn of the WestZone, SOME/IP instance id 1");
}

/** WestZoneHorn_Main (TimingEvent 10 ms): the status. */
FUNC(void, RTE_APPL_CODE) WestZoneHorn_Main(void)
{
    WestZoneHorn_WriteStatus();
}

/* ---- BodyHorn: the server runnables of BodyHornCommand ---- */

/** BodyHorn.SetIsActive (OperationInvokedEvent): Vehicle.Body.Horn.IsActive. */
FUNC(void, RTE_APPL_CODE) WestZoneHorn_BodyHorn_SetIsActive(boolean IsActive, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_SetBool(&WestZoneHorn_BodyHorn.IsActive, (IsActive != FALSE) ? TRUE : FALSE, &WestZoneHorn_BodyHornTx.Changed);
    *Result = result;
    WestZoneHorn_LogCommand("BodyHorn.SetIsActive", 1u, (sint32)IsActive, 0, result);
}

#define WestZoneHorn_STOP_SEC_CODE
#include "WestZoneHorn_MemMap.h"
