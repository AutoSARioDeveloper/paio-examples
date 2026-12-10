/* EastZoneRearviewMirror.c - CabinRearviewMirror of the EastZone (right side of the vehicle (passenger side)), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 2) of the service CabinRearviewMirror,
 * which the RTE carries over SOME/IP to the Vehicle Computer: rear-view mirror.
 * its status goes out through the port CabinRearviewMirrorStatus (sender-receiver); each operation of its port CabinRearviewMirrorCommand (client-server) is served by its own runnable.
 * EastZoneRearviewMirror_Main (10 ms) writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "EBCM", context "RVMR").
 *
 * Software requirements: zone.status, zone.commands, zone.log.
 */
#include "EastZoneRearviewMirror.h"
#include "Rte_EastZoneRearviewMirror.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static RearviewMirrorStatus EastZoneRearviewMirror_CabinRearviewMirror;
static Bcm_TxType EastZoneRearviewMirror_CabinRearviewMirrorTx;

#define EastZoneRearviewMirror_START_SEC_CODE
#include "EastZoneRearviewMirror_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *EastZoneRearviewMirror_ResultText(CommandResultType result)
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
static void EastZoneRearviewMirror_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void EastZoneRearviewMirror_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void EastZoneRearviewMirror_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZoneRearviewMirror_AddText(&args, text);
    EastZoneRearviewMirror_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void EastZoneRearviewMirror_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZoneRearviewMirror_AddText(&args, "CMD");
    EastZoneRearviewMirror_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    EastZoneRearviewMirror_AddText(&args, EastZoneRearviewMirror_ResultText(result));
    EastZoneRearviewMirror_Send(&args, buffer);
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
static void EastZoneRearviewMirror_WriteStatus(void)
{
    if (Bcm_TxDue(&EastZoneRearviewMirror_CabinRearviewMirrorTx) != FALSE)
    {
        (void)Rte_Write_CabinRearviewMirrorStatus_Status(EastZoneRearviewMirror_CabinRearviewMirror);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** EastZoneRearviewMirror_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) EastZoneRearviewMirror_Init(void)
{
    EastZoneRearviewMirror_CabinRearviewMirrorTx.Changed = TRUE;
    EastZoneRearviewMirror_Log("EastZoneRearviewMirror started: CabinRearviewMirror of the EastZone, SOME/IP instance id 2");
}

/** EastZoneRearviewMirror_Main (TimingEvent 10 ms): the status. */
FUNC(void, RTE_APPL_CODE) EastZoneRearviewMirror_Main(void)
{
    EastZoneRearviewMirror_WriteStatus();
}

/* ---- CabinRearviewMirror: the server runnables of CabinRearviewMirrorCommand ---- */

/** CabinRearviewMirror.SetDimmingLevel (OperationInvokedEvent): Vehicle.Cabin.RearviewMirror.DimmingLevel. */
FUNC(void, RTE_APPL_CODE) EastZoneRearviewMirror_CabinRearviewMirror_SetDimmingLevel(uint8 DimmingLevel, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (DimmingLevel > 100u)
    {
        result = CommandResult_OUT_OF_RANGE; /* VSS range 0..100 % */
    }
    else
    {
        Bcm_Set8(&EastZoneRearviewMirror_CabinRearviewMirror.DimmingLevel, DimmingLevel, &EastZoneRearviewMirror_CabinRearviewMirrorTx.Changed);
    }
    *Result = result;
    EastZoneRearviewMirror_LogCommand("CabinRearviewMirror.SetDimmingLevel", 1u, (sint32)DimmingLevel, 0, result);
}

#define EastZoneRearviewMirror_STOP_SEC_CODE
#include "EastZoneRearviewMirror_MemMap.h"
