/* SwcProvider.c - SOMEIP PROVIDER: the server of SvcTelemetry and of SvcCalc.
 *
 * The application talks to the RTE only. Every 100 ms SwcProvider_Step writes the notifier `ev` and
 * every second the large event `tpMsg` (SOME/IP-TP segments it on the wire). SwcProvider_Calc answers
 * SvcCalc.Calc with the sum of its two operands and SwcProvider_ping counts the fire-and-forget calls.
 * The markers go through the Log and Trace service port RpDltLog as verbose messages: a text argument
 * and, where a marker carries one, an unsigned 32-bit argument (PRTE_DltArg). Each kind is written its
 * first five times.
 */
#include "SwcProvider.h"
#include "Rte_SwcProvider.h"
#include "PRTE_DltArg.h"

/* "SWCP" / "NODE" - the DltSwcApplicationId / DltSwcContextId of the DltSwc entry of this SW-C. */
#define SWC_PROVIDER_APP_ID       (0x53574350u)
#define SWC_PROVIDER_CONTEXT_ID   (0x4E4F4445u)
/* SWS_ComM_00672: ComM_ModeType 2 = COMM_FULL_COMMUNICATION (the BSW macro is not visible here). */
#define SWCPROVIDER_COMM_FULL     ((ComM_ModeType)2u)
#define SWCPROVIDER_MARKERS       (5u)
#define SWCPROVIDER_TP_BYTES      (3000u)
/* Longest text argument of a marker. */
#define SWCPROVIDER_TEXT_MAX      (48u)

static uint16 SwcProvider_Counter = 0u;
static uint8 SwcProvider_TxCount = 0u;
static uint8 SwcProvider_TpCount = 0u;
static uint8 SwcProvider_CalcCount = 0u;
static uint8 SwcProvider_PingCount = 0u;
static PrteTpMsgT SwcProvider_Msg;

#define SwcProvider_START_SEC_CODE
#include "SwcProvider_MemMap.h"

static void SwcProvider_Marker(const char *text, boolean withValue, uint32 value)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;
    Dlt_MessageLogInfoType logInfo;
    uint8 bytes[SWCPROVIDER_TEXT_MAX];
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < SWCPROVIDER_TEXT_MAX))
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
    logInfo.contextId = SWC_PROVIDER_CONTEXT_ID;
    logInfo.appId = SWC_PROVIDER_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, buffer, args.Length);
}

/** SwcProvider_Init (InitEvent): request FULL communication as ComM user UsrNode. */
FUNC(void, RTE_APPL_CODE) SwcProvider_Init(void)
{
    if (Rte_Call_UR_UsrNode_RequestComMode(SWCPROVIDER_COMM_FULL) == E_OK)
    {
        SwcProvider_Marker("PROVIDER APP: RequestComMode(FULL)", FALSE, 0u);
    }
}

/** SwcProvider_Step (TimingEvent 0.1 s): the notifier, then once a second the large event. */
FUNC(void, RTE_APPL_CODE) SwcProvider_Step(void)
{
    PrteEvT ev;
    uint16 i;

    SwcProvider_Counter++;
    ev.val = (PrteU16T)(0xA000u | (SwcProvider_Counter & 0x0FFFu));
    ev.flag = 0x5Au;
    if ((Rte_Write_PpTele_ev(ev) == E_OK) && (SwcProvider_TxCount < 1u))
    {
        SwcProvider_TxCount++;
        SwcProvider_Marker("PROVIDER TX: ev written", TRUE, ev.val);
    }

    if ((SwcProvider_Counter % 10u) == 0u)
    {
        for (i = 0u; i < SWCPROVIDER_TP_BYTES; i++)
        {
            SwcProvider_Msg.Bytes[i] = (uint8)(SwcProvider_Counter + i);
        }
        if ((Rte_Write_PpTele_tpMsg(SwcProvider_Msg) == E_OK) && (SwcProvider_TpCount < SWCPROVIDER_MARKERS))
        {
            SwcProvider_TpCount++;
            SwcProvider_Marker("PROVIDER TX: tpMsg written", TRUE, SwcProvider_Msg.Bytes[0]);
        }
    }
}

/** SwcProvider_Calc (OperationInvokedEvent): the server of SvcCalc.Calc. */
FUNC(Std_ReturnType, RTE_APPL_CODE) SwcProvider_Calc(P2CONST(PrteCalcInT, AUTOMATIC, RTE_APPL_DATA) opIn,
                                                     P2VAR(PrteU16T, AUTOMATIC, RTE_APPL_DATA) sum)
{
    *sum = (PrteU16T)(opIn->a + opIn->b);
    if (SwcProvider_CalcCount < SWCPROVIDER_MARKERS)
    {
        SwcProvider_CalcCount++;
        SwcProvider_Marker("PROVIDER RX: Calc request, sum", TRUE, *sum);
    }
    return E_OK;
}

/** SwcProvider_ping (OperationInvokedEvent): the fire-and-forget method. */
FUNC(void, RTE_APPL_CODE) SwcProvider_ping(void)
{
    if (SwcProvider_PingCount < SWCPROVIDER_MARKERS)
    {
        SwcProvider_PingCount++;
        SwcProvider_Marker("PROVIDER RX: ping", TRUE, SwcProvider_PingCount);
    }
}

#define SwcProvider_STOP_SEC_CODE
#include "SwcProvider_MemMap.h"
