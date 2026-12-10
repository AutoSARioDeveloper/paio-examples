/* ContactorControl.c - High voltage state machine: precharge, the positive and negative contactors, active discharge. (BatteryManagement, traction battery under the floor), ZONAL_ARCH example.
 *
 * ContactorControl_Main (10 ms) connects the battery to the high voltage bus on request (negative contactor and precharge, then the positive contactor) and disconnects it with an active discharge.
 * CAN frames (on EastZone's CAN FD bus): writes BmsHv, reads BmsCommand.
 * Links inside BatteryManagement: gives HvState, takes PackState.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "BMSC", context "CONT").
 */
#include "ContactorControl.h"
#include "Rte_ContactorControl.h"
#include "PRTE_DltArg.h"

/* ---- the model ---------------------------------------------------------------------------------- */
static uint8 ContactorControl_State;
static float32 ContactorControl_DcLink;
static float32 ContactorControl_TimeS;

#define ContactorControl_START_SEC_CODE
#include "ContactorControl_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** Appends a text argument (at most EDGE_LOG_TEXT_MAX characters). */
static void ContactorControl_AddText(PRTE_DltArgBuilderType *args, const char *text)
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
    ContactorControl_AddText(&args, text);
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

/* ---- runnables ------------------------------------------------------------------------------- */

/** ContactorControl_Init (InitEvent): the initial state of the component. */
FUNC(void, RTE_APPL_CODE) ContactorControl_Init(void)
{
    ContactorControl_State = 0u /* INIT */;
    ContactorControl_DcLink = 0.0f;
    ContactorControl_TimeS = 0.0f;
    Edge_LogValue("ContactorControl started on BatteryManagement", 0);
}

/** ContactorControl_Main (TimingEvent 10 ms): connects the battery to the high voltage bus on request (negative contactor and precharge, then the positive contactor) and disconnects it with an active discharge. */
FUNC(void, RTE_APPL_CODE) ContactorControl_Main(void)
{
    boolean BmsCommand_HighVoltageRequest = FALSE;
    float32 PackState_StateOfCharge = 0.0f;
    float32 PackState_Current = 0.0f;
    float32 PackState_Voltage = 0.0f;

    (void)Rte_Read_BmsCommand_HighVoltageRequest(&BmsCommand_HighVoltageRequest);
    (void)Rte_Read_PackState_StateOfCharge(&PackState_StateOfCharge);
    (void)Rte_Read_PackState_Current(&PackState_Current);
    (void)Rte_Read_PackState_Voltage(&PackState_Voltage);

    boolean request = BmsCommand_HighVoltageRequest;
    float32 voltage = PackState_Voltage;
    uint8 next = ContactorControl_State;

    ContactorControl_TimeS = ContactorControl_TimeS + 0.01f;
    if (ContactorControl_State == 0u /* INIT */)
    {
        next = 1u /* OFF */;
    }
    else if ((ContactorControl_State == 1u /* OFF */) && (request != FALSE))
    {
        next = 4u /* PRE_ON */;
    }
    else if (ContactorControl_State == 4u /* PRE_ON */)
    {
        /* edge.hv: the precharge resistor charges the DC link for 0.5 s */
        ContactorControl_DcLink = ContactorControl_DcLink + ((voltage - ContactorControl_DcLink) * 0.08f);
        if (request == FALSE)
        {
            next = 5u /* PRE_OFF */;
        }
        else if (ContactorControl_TimeS >= 0.5f)
        {
            next = 2u /* ON */;
        }
        else
        {
        }
    }
    else if (ContactorControl_State == 2u /* ON */)
    {
        ContactorControl_DcLink = voltage;
        if (request == FALSE)
        {
            next = 5u /* PRE_OFF */;
        }
    }
    else if (ContactorControl_State == 5u /* PRE_OFF */)
    {
        /* edge.hv: the active discharge empties the DC link in 0.3 s */
        ContactorControl_DcLink = ContactorControl_DcLink * 0.866667f;
        if (ContactorControl_TimeS >= 0.3f)
        {
            next = 1u /* OFF */;
            ContactorControl_DcLink = 0.0f;
        }
    }
    else
    {
    }
    if (next != ContactorControl_State)
    {
        ContactorControl_State = next;
        ContactorControl_TimeS = 0.0f;
        Edge_LogValue("HV state (TT_HighVoltageStatus)", (sint32)next);
    }

    (void)Rte_Write_HvState_Connected((ContactorControl_State == 2u /* ON */) ? TRUE : FALSE);
    (void)Rte_Write_BmsHv_HighVoltageStatus(ContactorControl_State);
    (void)Rte_Write_BmsHv_PositiveContactorClosed((ContactorControl_State == 2u /* ON */) ? TRUE : FALSE);
    (void)Rte_Write_BmsHv_NegativeContactorClosed(((ContactorControl_State == 2u /* ON */) || (ContactorControl_State == 4u /* PRE_ON */) || (ContactorControl_State == 5u /* PRE_OFF */)) ? TRUE : FALSE);
    (void)Rte_Write_BmsHv_PrechargeContactorClosed((ContactorControl_State == 4u /* PRE_ON */) ? TRUE : FALSE);
    (void)Rte_Write_BmsHv_DcLinkVoltage(Edge_ToU16((ContactorControl_DcLink / 0.1f)));
}

#define ContactorControl_STOP_SEC_CODE
#include "ContactorControl_MemMap.h"
