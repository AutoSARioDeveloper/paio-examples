/* SouthZoneConvertible.c - CabinConvertible of the SouthZone (rear of the vehicle), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 3) of the service CabinConvertible,
 * which the RTE carries over SOME/IP to the Vehicle Computer: roof mechanism (none on the sedan: UNDEFINED).
 * its status goes out through the port CabinConvertibleStatus (sender-receiver).
 * SouthZoneConvertible_Main (10 ms) writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "SBCM", context "CONV").
 *
 * Software requirements: zone.status, zone.log.
 */
#include "SouthZoneConvertible.h"
#include "Rte_SouthZoneConvertible.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static ConvertibleStatus SouthZoneConvertible_CabinConvertible;
static Bcm_TxType SouthZoneConvertible_CabinConvertibleTx;

#define SouthZoneConvertible_START_SEC_CODE
#include "SouthZoneConvertible_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** Appends a text argument (at most BCM_LOG_TEXT_MAX characters). */
static void SouthZoneConvertible_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void SouthZoneConvertible_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void SouthZoneConvertible_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    SouthZoneConvertible_AddText(&args, text);
    SouthZoneConvertible_Send(&args, buffer);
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
static void SouthZoneConvertible_WriteStatus(void)
{
    if (Bcm_TxDue(&SouthZoneConvertible_CabinConvertibleTx) != FALSE)
    {
        (void)Rte_Write_CabinConvertibleStatus_Status(SouthZoneConvertible_CabinConvertible);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** SouthZoneConvertible_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) SouthZoneConvertible_Init(void)
{
    /* CabinConvertible */
    /* a sedan: no roof mechanism */
    SouthZoneConvertible_CabinConvertible.Status = ConvertibleStatus_UNDEFINED;
    SouthZoneConvertible_CabinConvertibleTx.Changed = TRUE;
    SouthZoneConvertible_Log("SouthZoneConvertible started: CabinConvertible of the SouthZone, SOME/IP instance id 3");
}

/** SouthZoneConvertible_Main (TimingEvent 10 ms): the status. */
FUNC(void, RTE_APPL_CODE) SouthZoneConvertible_Main(void)
{
    SouthZoneConvertible_WriteStatus();
}

#define SouthZoneConvertible_STOP_SEC_CODE
#include "SouthZoneConvertible_MemMap.h"
