/* SouthZoneRearSpoiler.c - BodyRearMainSpoiler of the SouthZone (rear of the vehicle), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 3) of the service BodyRearMainSpoiler,
 * which the RTE carries over SOME/IP to the Vehicle Computer: rear spoiler actuator.
 * its status goes out through the port BodyRearMainSpoilerStatus (sender-receiver); each operation of its port BodyRearMainSpoilerCommand (client-server) is served by its own runnable.
 * SouthZoneRearSpoiler_Main (10 ms) writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "SBCM", context "SPLR").
 *
 * Software requirements: zone.status, zone.commands, zone.log.
 */
#include "SouthZoneRearSpoiler.h"
#include "Rte_SouthZoneRearSpoiler.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static RearMainSpoilerStatus SouthZoneRearSpoiler_BodyRearMainSpoiler;
static Bcm_TxType SouthZoneRearSpoiler_BodyRearMainSpoilerTx;

#define SouthZoneRearSpoiler_START_SEC_CODE
#include "SouthZoneRearSpoiler_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *SouthZoneRearSpoiler_ResultText(CommandResultType result)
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
static void SouthZoneRearSpoiler_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void SouthZoneRearSpoiler_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void SouthZoneRearSpoiler_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    SouthZoneRearSpoiler_AddText(&args, text);
    SouthZoneRearSpoiler_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void SouthZoneRearSpoiler_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    SouthZoneRearSpoiler_AddText(&args, "CMD");
    SouthZoneRearSpoiler_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    SouthZoneRearSpoiler_AddText(&args, SouthZoneRearSpoiler_ResultText(result));
    SouthZoneRearSpoiler_Send(&args, buffer);
}

/* ---- helpers --------------------------------------------------------------------------------------- */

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
static void SouthZoneRearSpoiler_WriteStatus(void)
{
    if (Bcm_TxDue(&SouthZoneRearSpoiler_BodyRearMainSpoilerTx) != FALSE)
    {
        (void)Rte_Write_BodyRearMainSpoilerStatus_Status(SouthZoneRearSpoiler_BodyRearMainSpoiler);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** SouthZoneRearSpoiler_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) SouthZoneRearSpoiler_Init(void)
{
    SouthZoneRearSpoiler_BodyRearMainSpoilerTx.Changed = TRUE;
    SouthZoneRearSpoiler_Log("SouthZoneRearSpoiler started: BodyRearMainSpoiler of the SouthZone, SOME/IP instance id 3");
}

/** SouthZoneRearSpoiler_Main (TimingEvent 10 ms): the status. */
FUNC(void, RTE_APPL_CODE) SouthZoneRearSpoiler_Main(void)
{
    SouthZoneRearSpoiler_WriteStatus();
}

/* ---- BodyRearMainSpoiler: the server runnables of BodyRearMainSpoilerCommand ---- */

/** BodyRearMainSpoiler.SetRearMainSpoilerPosition (OperationInvokedEvent): Vehicle.Body.RearMainSpoilerPosition. */
FUNC(void, RTE_APPL_CODE) SouthZoneRearSpoiler_BodyRearMainSpoiler_SetRearMainSpoilerPosition(float32 RearMainSpoilerPosition, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (!((RearMainSpoilerPosition >= 0.0f) && (RearMainSpoilerPosition <= 100.0f)))
    {
        result = CommandResult_OUT_OF_RANGE; /* VSS range 0..100 % */
    }
    else
    {
        SouthZoneRearSpoiler_BodyRearMainSpoiler.RearMainSpoilerPosition = RearMainSpoilerPosition;
        SouthZoneRearSpoiler_BodyRearMainSpoilerTx.Changed = TRUE;
    }
    *Result = result;
    SouthZoneRearSpoiler_LogCommand("BodyRearMainSpoiler.SetRearMainSpoilerPosition", 1u, (sint32)RearMainSpoilerPosition, 0, result);
}

#define SouthZoneRearSpoiler_STOP_SEC_CODE
#include "SouthZoneRearSpoiler_MemMap.h"
