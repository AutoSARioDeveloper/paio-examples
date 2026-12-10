/* SwcConsumer.c - SOMEIP CONSUMER: the client of SvcTelemetry and of SvcCalc.
 *
 * The application talks to the RTE only. Every 100 ms SwcConsumer_Step reads the notifier `ev` and the
 * large event `tpMsg` (a received record carries the tag of the PROVIDER; the 3000 bytes of tpMsg are
 * checked to arrive whole), polls the response of the outstanding SvcCalc.Calc call and checks its sum,
 * and once a second calls SvcCalc.Calc again. SvcCalc.ping has no response, and the pinned generator
 * leaves a request-only call outstanding for good (ledger P-ITEM RTE-CS-REQUEST-ONLY), so it is called
 * once, after the server answered. The markers go through the Log and Trace service port RpDltLog as
 * verbose messages: a text argument and, where a marker carries one, an unsigned 32-bit argument
 * (PRTE_DltArg). Each kind is written its first five times.
 */
#include "SwcConsumer.h"
#include "Rte_SwcConsumer.h"
#include "PRTE_DltArg.h"

/* "SWCC" / "NODE" - the DltSwcApplicationId / DltSwcContextId of the DltSwc entry of this SW-C. */
#define SWC_CONSUMER_APP_ID       (0x53574343u)
#define SWC_CONSUMER_CONTEXT_ID   (0x4E4F4445u)
/* SWS_ComM_00672: ComM_ModeType 2 = COMM_FULL_COMMUNICATION (the BSW macro is not visible here). */
#define SWCCONSUMER_COMM_FULL     ((ComM_ModeType)2u)
#define SWCCONSUMER_MARKERS       (5u)
#define SWCCONSUMER_TP_BYTES      (3000u)
/* Longest text argument of a marker. */
#define SWCCONSUMER_TEXT_MAX      (48u)

static uint16 SwcConsumer_Counter = 0u;
static boolean SwcConsumer_CallPending = FALSE;
static PrteU16T SwcConsumer_Expected = 0u;
static uint8 SwcConsumer_SumCount = 0u;
static boolean SwcConsumer_PingSent = FALSE;
static PrteU16T SwcConsumer_LastVal = 0u;
static uint8 SwcConsumer_LastTp = 0u;
static uint8 SwcConsumer_EvCount = 0u;
static uint8 SwcConsumer_TpCount = 0u;
static PrteTpMsgT SwcConsumer_Msg;

#define SwcConsumer_START_SEC_CODE
#include "SwcConsumer_MemMap.h"

static void SwcConsumer_Marker(const char *text, boolean withValue, uint32 value)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;
    Dlt_MessageLogInfoType logInfo;
    uint8 bytes[SWCCONSUMER_TEXT_MAX];
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < SWCCONSUMER_TEXT_MAX))
    {
        bytes[length] = (uint8)text[length];
        length++;
    }
    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    (void)PRTE_DltArg_AddString(&args, bytes, length);
    if (withValue != FALSE)
    {
        (void)PRTE_DltArg_AddUint32(&args, value);
    }
    logInfo.argCount = args.ArgCount;
    logInfo.logLevel = DLT_LOG_INFO;
    logInfo.options = 0u;
    logInfo.contextId = SWC_CONSUMER_CONTEXT_ID;
    logInfo.appId = SWC_CONSUMER_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, buffer, args.Length);
}

/** SwcConsumer_Init (InitEvent): request FULL communication as ComM user UsrNode. */
FUNC(void, RTE_APPL_CODE) SwcConsumer_Init(void)
{
    if (Rte_Call_UR_UsrNode_RequestComMode(SWCCONSUMER_COMM_FULL) == E_OK)
    {
        SwcConsumer_Marker("CONSUMER APP: RequestComMode(FULL)", FALSE, 0u);
    }
}

/** Reads the notifier and the large event of SvcTelemetry. */
static void SwcConsumer_ReadTelemetry(void)
{
    PrteEvT ev;
    uint16 i;
    boolean whole = TRUE;

    ev.val = 0u;
    ev.flag = 0u;
    if (Rte_Read_RpTele_ev(&ev) == E_OK)
    {
        if (((ev.val & 0xF000u) == 0xA000u) && (ev.flag == 0x5Au) && (ev.val != SwcConsumer_LastVal))
        {
            SwcConsumer_LastVal = ev.val;
            if (SwcConsumer_EvCount < SWCCONSUMER_MARKERS)
            {
                SwcConsumer_EvCount++;
                SwcConsumer_Marker("CONSUMER RX: ev received", TRUE, ev.val);
            }
        }
    }
    SwcConsumer_Msg.Bytes[0] = 0u;
    if (Rte_Read_RpTele_tpMsg(&SwcConsumer_Msg) == E_OK)
    {
        for (i = 0u; i < SWCCONSUMER_TP_BYTES; i++)
        {
            if (SwcConsumer_Msg.Bytes[i] != (uint8)(SwcConsumer_Msg.Bytes[0] + i))
            {
                whole = FALSE;
            }
        }
        if ((SwcConsumer_Msg.Bytes[0] != SwcConsumer_LastTp) && (SwcConsumer_Msg.Bytes[0] != 0u))
        {
            SwcConsumer_LastTp = SwcConsumer_Msg.Bytes[0];
            if (SwcConsumer_TpCount < SWCCONSUMER_MARKERS)
            {
                SwcConsumer_TpCount++;
                SwcConsumer_Marker((whole != FALSE) ? "CONSUMER RX: tpMsg 3000 bytes intact"
                                                    : "CONSUMER RX: tpMsg DAMAGED",
                                   TRUE,
                                   SwcConsumer_Msg.Bytes[0]);
            }
        }
    }
}

/** SwcConsumer_Step (TimingEvent 0.1 s): the events, the Calc response, once a second the Calc call. */
FUNC(void, RTE_APPL_CODE) SwcConsumer_Step(void)
{
    PrteCalcInT in;
    PrteU16T sum = 0u;

    SwcConsumer_Counter++;
    SwcConsumer_ReadTelemetry();

    if (SwcConsumer_CallPending != FALSE)
    {
        Std_ReturnType result = Rte_Result_RpCalc_Calc(&sum);
        if (result == E_OK)
        {
            SwcConsumer_CallPending = FALSE;
            if (SwcConsumer_SumCount < SWCCONSUMER_MARKERS)
            {
                SwcConsumer_SumCount++;
                SwcConsumer_Marker((sum == SwcConsumer_Expected) ? "CONSUMER RX: Calc sum correct"
                                                                 : "CONSUMER RX: Calc sum WRONG",
                                   TRUE,
                                   sum);
            }
            if ((SwcConsumer_PingSent == FALSE) && (Rte_Call_RpCalc_ping() == E_OK))
            {
                SwcConsumer_PingSent = TRUE;
                SwcConsumer_Marker("CONSUMER TX: ping sent", FALSE, 0u);
            }
        }
        else if (result != RTE_E_NO_DATA)
        {
            /* the call ended without a response (its timeout): call again in the next second */
            SwcConsumer_CallPending = FALSE;
        }
        else
        {
            /* the response has not arrived yet */
        }
    }

    if (((SwcConsumer_Counter % 10u) == 0u) && (SwcConsumer_CallPending == FALSE))
    {
        in.a = (PrteU16T)SwcConsumer_Counter;
        in.b = 0x1111u;
        SwcConsumer_Expected = (PrteU16T)(in.a + in.b);
        if (Rte_Call_RpCalc_Calc(&in) == E_OK)
        {
            SwcConsumer_CallPending = TRUE;
        }
    }
}

#define SwcConsumer_STOP_SEC_CODE
#include "SwcConsumer_MemMap.h"
