/* StabilityControl.c - ABS, ESC and TCS: enabled on request, TCS engaged while the rear wheels slip. (BrakeControl, front of the vehicle, brake booster), ZONAL_ARCH example.
 *
 * StabilityControl_Main (10 ms) takes the ABS, ESC and TCS enables of its zone, engages the traction control while the driven wheels slip and writes the functions.
 * CAN frames (on WestZone's CAN FD bus): writes BrkStability, reads BrkCommand.
 * Links inside BrakeControl: takes WheelSpeeds.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "BRKC", context "STAB").
 */
#include "StabilityControl.h"
#include "Rte_StabilityControl.h"
#include "PRTE_DltArg.h"

/* ---- the model ---------------------------------------------------------------------------------- */
static boolean StabilityControl_TcsEngaged;

#define StabilityControl_START_SEC_CODE
#include "StabilityControl_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** Appends a text argument (at most EDGE_LOG_TEXT_MAX characters). */
static void StabilityControl_AddText(PRTE_DltArgBuilderType *args, const char *text)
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
    StabilityControl_AddText(&args, text);
    (void)PRTE_DltArg_AddSint32(&args, value);
    logInfo.argCount = args.ArgCount;
    logInfo.logLevel = DLT_LOG_INFO;
    logInfo.options = 0u;
    logInfo.contextId = EDGE_DLT_CONTEXT_ID;
    logInfo.appId = EDGE_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, buffer, args.Length);
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** StabilityControl_Init (InitEvent): the initial state of the component. */
FUNC(void, RTE_APPL_CODE) StabilityControl_Init(void)
{
    StabilityControl_TcsEngaged = FALSE;
    Edge_LogValue("StabilityControl started on BrakeControl", 0);
}

/** StabilityControl_Main (TimingEvent 10 ms): takes the ABS, ESC and TCS enables of its zone, engages the traction control while the driven wheels slip and writes the functions. */
FUNC(void, RTE_APPL_CODE) StabilityControl_Main(void)
{
    boolean BrkCommand_AbsEnable = FALSE;
    boolean BrkCommand_EscEnable = FALSE;
    boolean BrkCommand_TcsEnable = FALSE;
    float32 WheelSpeeds_FrontAverage = 0.0f;
    float32 WheelSpeeds_RearAverage = 0.0f;

    (void)Rte_Read_BrkCommand_AbsEnable(&BrkCommand_AbsEnable);
    (void)Rte_Read_BrkCommand_EscEnable(&BrkCommand_EscEnable);
    (void)Rte_Read_BrkCommand_TcsEnable(&BrkCommand_TcsEnable);
    (void)Rte_Read_WheelSpeeds_FrontAverage(&WheelSpeeds_FrontAverage);
    (void)Rte_Read_WheelSpeeds_RearAverage(&WheelSpeeds_RearAverage);

    float32 front = WheelSpeeds_FrontAverage;
    float32 rear = WheelSpeeds_RearAverage;
    float32 slip = 0.0f;
    boolean tcs = BrkCommand_TcsEnable;

    /* edge.stability: the slip of the rear wheels in percent of the front wheel speed */
    if (front > 5.0f)
    {
        slip = ((rear - front) * 100.0f) / front;
    }
    /* edge.stability: TCS engages above 8 % slip and releases below 3 % */
    if ((tcs != FALSE) && (StabilityControl_TcsEngaged == FALSE) && (slip > 8.0f))
    {
        StabilityControl_TcsEngaged = TRUE;
        Edge_LogValue("TCS engaged, slip (0.1 %)", (sint32)(slip * 10.0f));
    }
    else if ((StabilityControl_TcsEngaged != FALSE) && ((tcs == FALSE) || (slip < 3.0f)))
    {
        StabilityControl_TcsEngaged = FALSE;
        Edge_LogValue("TCS released, slip (0.1 %)", (sint32)(slip * 10.0f));
    }
    else
    {
    }

    (void)Rte_Write_BrkStability_AbsEnabled(BrkCommand_AbsEnable);
    (void)Rte_Write_BrkStability_AbsEngaged(FALSE);
    (void)Rte_Write_BrkStability_AbsError(FALSE);
    (void)Rte_Write_BrkStability_EscEnabled(BrkCommand_EscEnable);
    (void)Rte_Write_BrkStability_EscEngaged(FALSE);
    (void)Rte_Write_BrkStability_EscError(FALSE);
    (void)Rte_Write_BrkStability_TcsEnabled(tcs);
    (void)Rte_Write_BrkStability_TcsEngaged(StabilityControl_TcsEngaged);
    (void)Rte_Write_BrkStability_TcsError(FALSE);
}

#define StabilityControl_STOP_SEC_CODE
#include "StabilityControl_MemMap.h"
