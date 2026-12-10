/* ChargeSessionControl.c - DC charging session with the station: the CAAM charging indication, the current within the battery limits, the end at the charge limit. (ChargeControl, rear right charging port), ZONAL_ARCH example.
 *
 * ChargeSessionControl_Main (10 ms) runs the charging session: the connection states, the station handshake, DC charging up to the charge limit and the end of charging.
 * CAN frames (on EastZone's CAN FD bus): writes ChgSession, reads BmsPack, reads ChgSessionCommand.
 * Links inside ChargeControl: takes ChargePortState.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "CHGC", context "SESS").
 */
#include "ChargeSessionControl.h"
#include "Rte_ChargeSessionControl.h"
#include "PRTE_DltArg.h"

/* ---- the model ---------------------------------------------------------------------------------- */
static uint8 ChargeSessionControl_Indicator;
static float32 ChargeSessionControl_Current;
static float32 ChargeSessionControl_TimeS;

#define ChargeSessionControl_START_SEC_CODE
#include "ChargeSessionControl_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** Appends a text argument (at most EDGE_LOG_TEXT_MAX characters). */
static void ChargeSessionControl_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < EDGE_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** edge.log: a state of the component and a value, one verbose INFO message. */
static void Edge_LogValue(const char *text, sint32 value)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;
    Dlt_MessageLogInfoType logInfo;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    ChargeSessionControl_AddText(&args, text);
    (void)PRTE_DltArg_AddSint32(&args, value);
    logInfo.argCount = args.ArgCount;
    logInfo.logLevel = DLT_LOG_INFO;
    logInfo.options = 0u;
    logInfo.contextId = EDGE_DLT_CONTEXT_ID;
    logInfo.appId = EDGE_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, buffer, args.Length);
}

/* ---- helpers --------------------------------------------------------------------------------------- */

/** A float32 rounded to the nearest uint16, held inside its range. */
static uint16 Edge_ToU16(float32 value)
{
    uint16 result;

    if (value <= 0.0f)
    {
        result = 0u;
    }
    else if (value >= 65535.0f)
    {
        result = 65535u;
    }
    else
    {
        result = (uint16)(value + 0.5f);
    }
    return result;
}

/** A float32 held inside [low, high]. */
static float32 Edge_Clamp(float32 value, float32 low, float32 high)
{
    float32 result = value;

    if (result < low)
    {
        result = low;
    }
    if (result > high)
    {
        result = high;
    }
    return result;
}

/** A value moved towards its target by at most one step. */
static float32 Edge_Approach(float32 value, float32 target, float32 step)
{
    float32 result;

    if (value < (target - step))
    {
        result = value + step;
    }
    else if (value > (target + step))
    {
        result = value - step;
    }
    else
    {
        result = target;
    }
    return result;
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** ChargeSessionControl_Init (InitEvent): the initial state of the component. */
FUNC(void, RTE_APPL_CODE) ChargeSessionControl_Init(void)
{
    ChargeSessionControl_Indicator = 0u /* STOP */;
    ChargeSessionControl_Current = 0.0f;
    ChargeSessionControl_TimeS = 0.0f;
    Edge_LogValue("ChargeSessionControl started on ChargeControl", 0);
}

/** ChargeSessionControl_Main (TimingEvent 10 ms): runs the charging session: the connection states, the station handshake, DC charging up to the charge limit and the end of charging. */
FUNC(void, RTE_APPL_CODE) ChargeSessionControl_Main(void)
{
    uint16 BmsPack_StateOfCharge = 0;
    uint16 BmsPack_StateOfChargeDisplayed = 0;
    uint8 BmsPack_StateOfHealth = 0;
    uint16 BmsPack_PackVoltage = 0;
    sint16 BmsPack_PackCurrent = 0;
    uint16 BmsPack_MaxChargePower = 0;
    uint16 BmsPack_MaxDischargePower = 0;
    uint16 BmsPack_MaxChargeCurrent = 0;
    uint16 BmsPack_MaxChargeVoltage = 0;
    boolean BmsPack_ChargeAllowed = FALSE;
    boolean ChgSessionCommand_ChargeRequest = FALSE;
    uint8 ChgSessionCommand_ChargeLimit = 0;
    boolean ChargePortState_FlapOpen = FALSE;
    boolean ChargePortState_CableConnected = FALSE;
    boolean ChargePortState_CableLocked = FALSE;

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
    (void)Rte_Read_ChgSessionCommand_ChargeRequest(&ChgSessionCommand_ChargeRequest);
    (void)Rte_Read_ChgSessionCommand_ChargeLimit(&ChgSessionCommand_ChargeLimit);
    (void)Rte_Read_ChargePortState_FlapOpen(&ChargePortState_FlapOpen);
    (void)Rte_Read_ChargePortState_CableConnected(&ChargePortState_CableConnected);
    (void)Rte_Read_ChargePortState_CableLocked(&ChargePortState_CableLocked);

    boolean connected = ChargePortState_CableConnected;
    boolean ready = ((ChargePortState_CableLocked != FALSE) && (ChgSessionCommand_ChargeRequest != FALSE) && (BmsPack_ChargeAllowed != FALSE)) ? TRUE : FALSE;
    float32 soc = ((float32)BmsPack_StateOfCharge * 0.01f);
    float32 limit = (float32)ChgSessionCommand_ChargeLimit;
    float32 maxCurrent = ((float32)BmsPack_MaxChargeCurrent * 0.1f);
    float32 voltage = ((float32)BmsPack_PackVoltage * 0.1f);
    uint8 next = ChargeSessionControl_Indicator;
    float32 remaining = 0.0f;

    ChargeSessionControl_TimeS = ChargeSessionControl_TimeS + 0.01f;
    if ((ChargeSessionControl_Indicator == 4u /* PREPARE */) || (ChargeSessionControl_Indicator == 6u /* FAST_CHARGING */))
    {
        if (ready == FALSE)
        {
            next = 3u /* FULL_CONNECT */;
        }
        else if (soc >= limit)
        {
            next = 7u /* CHARGE_END */;
        }
        else if ((ChargeSessionControl_Indicator == 4u /* PREPARE */) && (ChargeSessionControl_TimeS >= 2.0f))
        {
            next = 6u /* FAST_CHARGING */;
        }
        else
        {
        }
    }
    else if (ChargeSessionControl_Indicator == 7u /* CHARGE_END */)
    {
        if ((ChgSessionCommand_ChargeRequest == FALSE) || (connected == FALSE))
        {
            next = (connected != FALSE) ? 3u /* FULL_CONNECT */ : 1u /* NO_CONNECT */;
        }
    }
    else if (connected != FALSE)
    {
        next = ((ready != FALSE) && (soc < limit)) ? 4u /* PREPARE */ : 3u /* FULL_CONNECT */;
    }
    else if (ChargePortState_FlapOpen != FALSE)
    {
        next = 1u /* NO_CONNECT */;
    }
    else
    {
        next = 0u /* STOP */;
    }
    if (next != ChargeSessionControl_Indicator)
    {
        ChargeSessionControl_Indicator = next;
        ChargeSessionControl_TimeS = 0.0f;
        Edge_LogValue("CHARGING (TT_ChargingIndicator), SOC (0.01 %)", ((sint32)next * 100000) + (sint32)(soc * 100.0f));
    }
    /* edge.charge: the current ramps at 100 A per second to the smaller of the station's 500 A and the battery's limit */
    if (ChargeSessionControl_Indicator == 6u /* FAST_CHARGING */)
    {
        ChargeSessionControl_Current = Edge_Approach(ChargeSessionControl_Current, Edge_Clamp(maxCurrent, 0.0f, 500.0f), 1.0f);
    }
    else
    {
        ChargeSessionControl_Current = 0.0f;
    }
    if ((ChargeSessionControl_Current > 1.0f) && (soc < limit))
    {
        remaining = (((limit - soc) / 100.0f) * 295200000.0f) / (voltage * ChargeSessionControl_Current);
    }

    (void)Rte_Write_ChgSession_Indicator(ChargeSessionControl_Indicator);
    (void)Rte_Write_ChgSession_Charging((ChargeSessionControl_Indicator == 6u /* FAST_CHARGING */) ? TRUE : FALSE);
    (void)Rte_Write_ChgSession_ChargeCurrent(Edge_ToU16((ChargeSessionControl_Current / 0.1f)));
    (void)Rte_Write_ChgSession_ChargeVoltage(Edge_ToU16(((ChargeSessionControl_Current > 0.0f) ? voltage : 0.0f / 0.1f)));
    (void)Rte_Write_ChgSession_StationMaxCurrent(Edge_ToU16(((connected != FALSE) ? 500.0f : 0.0f / 0.1f)));
    (void)Rte_Write_ChgSession_TimeToComplete(Edge_ToU16(remaining));
    (void)Rte_Write_ChgSession_ChargeLimit(ChgSessionCommand_ChargeLimit);
}

#define ChargeSessionControl_STOP_SEC_CODE
#include "ChargeSessionControl_MemMap.h"
