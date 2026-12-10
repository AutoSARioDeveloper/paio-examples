/***********************************************************************************************************************
 *  COPYRIGHT
 *  -------------------------------------------------------------------------------------------------------------------
 *  Copyright (c) 2026 by PopcornSAR Co.,Ltd. All rights reserved.
 *  This software is copyright protected and proprietary to PopcornSAR Co.,Ltd.
 *  PopcornSAR Co.,Ltd. grants to you only those rights as set out in the license conditions.
 *  All other rights remain with PopcornSAR Co.,Ltd.
 *  -------------------------------------------------------------------------------------------------------------------
 *  *******************************************************************************************************************/

/**
 * \file SwcNodeMonitor.c
 * \brief Application software component 'SwcNodeMonitor' on BCM — watches the two LIN slaves from BCM.
 *
 * SwcNodeMonitor_Step (TimingEvent 10 ms) works through the generated Rte API:
 *  - RpSwitchResponseError / RpLampResponseError: the response_error bit each slave's LinIf
 *    writes into its status frame (0x20, 0x21; SWS_LinIf_00764). A change is reported.
 *  - RpButtonEvent / RpLampFault: the codes of the event-triggered frame FrmBodyEvent 0x30
 *    (FrmSwitchEvent 0x31 from SWITCH, FrmLampEvent 0x32 from LAMP). A slave answers the header
 *    only when its code was written, so a new code is a new event; each is reported.
 *  - PpBacklightRequest: every 3 s a backlight level for SWITCH (20, 50, 80 %), written once:
 *    the signal is TRIGGERED, so Com hands the I-PDU to LinIf and FrmBacklightRequest 0x11 goes
 *    out in the sporadic slot FrmRequestSporadic.
 *  - PpSelfTestRequest: every 10 s (the first after 2 s) a self test request for LAMP with the
 *    next number, sent the same way as FrmSelfTestRequest 0x12.
 *
 * Logging goes through the Log and Trace service port RpDltLog
 * (SWS_Dlt_00644): one line per event. The Dlt hands every frame to the vECU
 * console, which prints it as one line.
 */

#include "SwcNodeMonitor.h"
#include "Rte_SwcNodeMonitor.h"
#include "PRTE_DltArg.h"

/* "NMON" / "LITE": the DltSwcApplicationId and DltSwcContextId of the DltSwc
 * container that configures the Log and Trace service port of this component. */
#define SWCNODEMONITOR_DLT_APP_ID         (0x4E4D4F4Eu)
#define SWCNODEMONITOR_DLT_CONTEXT_ID     (0x4C495445u)

/* Longest text argument of a log line. */
#define SWCNODEMONITOR_LOG_TEXT_MAX       (48u)

/** One log line under construction: the verbose argument list of the message. */
typedef struct
{
    Dlt_MessagePayloadType Buffer;
    PRTE_DltArgBuilderType Args;
} SwcNodeMonitor_LogType;

static const uint8 SwcNodeMonitor_Levels[3] = { 20u, 50u, 80u };

static uint8 SwcNodeMonitor_SwitchError = 0xFFu;
static uint8 SwcNodeMonitor_LampError = 0xFFu;
static uint8 SwcNodeMonitor_Button = 0u;
static uint8 SwcNodeMonitor_Fault = 0u;
static uint16 SwcNodeMonitor_Cycle = 0u;
static uint8 SwcNodeMonitor_LevelIndex = 0u;
static uint8 SwcNodeMonitor_SelfTest = 0u;

/** Appends one text argument (the text is copied into the uint8 form the
 *  argument builder takes; no libc in component code). */
static void SwcNodeMonitor_LogText(SwcNodeMonitor_LogType *log, const char *text)
{
    uint8 bytes[SWCNODEMONITOR_LOG_TEXT_MAX];
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < SWCNODEMONITOR_LOG_TEXT_MAX))
    {
        bytes[length] = (uint8)text[length];
        length++;
    }
    (void)PRTE_DltArg_AddString(&log->Args, bytes, length);
}

/** Starts a log line with its leading text. */
static void SwcNodeMonitor_LogBegin(SwcNodeMonitor_LogType *log, const char *text)
{
    PRTE_DltArg_Begin(&log->Args, log->Buffer, (uint16)sizeof(log->Buffer));
    SwcNodeMonitor_LogText(log, text);
}

/** Appends a named value: the name as a text argument, the value as a number. */
static void SwcNodeMonitor_LogValue(SwcNodeMonitor_LogType *log, const char *name, sint32 value)
{
    SwcNodeMonitor_LogText(log, name);
    (void)PRTE_DltArg_AddSint32(&log->Args, value);
}

/** Sends the line through the Log and Trace service port. */
static void SwcNodeMonitor_LogSend(SwcNodeMonitor_LogType *log, Dlt_MessageLogLevelType level)
{
    Dlt_MessageLogInfoType logInfo;

    logInfo.argCount = log->Args.ArgCount;
    logInfo.logLevel = level;
    logInfo.options = 0u;
    logInfo.contextId = SWCNODEMONITOR_DLT_CONTEXT_ID;
    logInfo.appId = SWCNODEMONITOR_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, log->Buffer, log->Args.Length);
}

/** One line: a text and one named value. */
static void SwcNodeMonitor_Log1(const char *text, const char *name, sint32 value)
{
    SwcNodeMonitor_LogType log;

    SwcNodeMonitor_LogBegin(&log, text);
    SwcNodeMonitor_LogValue(&log, name, value);
    SwcNodeMonitor_LogSend(&log, DLT_LOG_INFO);
}

/** Reports a change of a slave's response_error bit. */
static void SwcNodeMonitor_JudgeError(boolean error, uint8 *last, const char *text)
{
    uint8 now = (error != FALSE) ? 1u : 0u;

    if (now != *last)
    {
        *last = now;
        SwcNodeMonitor_Log1(text, "response error", (sint32)now);
    }
}

/** Entry point of RunnableEntity 'SwcNodeMonitor_Init' (InitEvent, once from Rte_Start). */
FUNC(void, RTE_APPL_CODE) SwcNodeMonitor_Init(void)
{
    SwcNodeMonitor_LogType log;

    SwcNodeMonitor_SwitchError = 0xFFu;
    SwcNodeMonitor_LampError = 0xFFu;
    SwcNodeMonitor_Button = 0u;
    SwcNodeMonitor_Fault = 0u;
    SwcNodeMonitor_Cycle = 0u;
    SwcNodeMonitor_LevelIndex = 0u;
    SwcNodeMonitor_SelfTest = 0u;
    SwcNodeMonitor_LogBegin(&log, "SwcNodeMonitor started");
    SwcNodeMonitor_LogSend(&log, DLT_LOG_INFO);
}

/** Entry point of RunnableEntity 'SwcNodeMonitor_Step' (TimingEvent 10 ms). */
FUNC(void, RTE_APPL_CODE) SwcNodeMonitor_Step(void)
{
    boolean switchError = FALSE;
    boolean lampError = FALSE;
    uint8 button = 0u;
    uint8 fault = 0u;

    (void)Rte_Read_RpSwitchResponseError_error(&switchError);
    (void)Rte_Read_RpLampResponseError_error(&lampError);
    SwcNodeMonitor_JudgeError(switchError, &SwcNodeMonitor_SwitchError, "SWITCH");
    SwcNodeMonitor_JudgeError(lampError, &SwcNodeMonitor_LampError, "LAMP");

    (void)Rte_Read_RpButtonEvent_code(&button);
    if (button != SwcNodeMonitor_Button)
    {
        SwcNodeMonitor_Button = button;
        SwcNodeMonitor_Log1("button event of SWITCH", "code", (sint32)button);
    }
    (void)Rte_Read_RpLampFault_code(&fault);
    if (fault != SwcNodeMonitor_Fault)
    {
        SwcNodeMonitor_Fault = fault;
        SwcNodeMonitor_Log1("self test result of LAMP", "code", (sint32)fault);
    }

    SwcNodeMonitor_Cycle++;
    if ((SwcNodeMonitor_Cycle % SWCNODEMONITOR_BACKLIGHT_CYCLES) == 0u)
    {
        uint8 level = SwcNodeMonitor_Levels[SwcNodeMonitor_LevelIndex];

        SwcNodeMonitor_LevelIndex = (uint8)((SwcNodeMonitor_LevelIndex + 1u) % 3u);
        (void)Rte_Write_PpBacklightRequest_level(level);
        SwcNodeMonitor_Log1("backlight request", "level", (sint32)level);
    }
    if ((SwcNodeMonitor_Cycle >= SWCNODEMONITOR_SELFTEST_FIRST) &&
        (((uint16)(SwcNodeMonitor_Cycle - SWCNODEMONITOR_SELFTEST_FIRST) % SWCNODEMONITOR_SELFTEST_CYCLES) == 0u))
    {
        SwcNodeMonitor_SelfTest = (uint8)((SwcNodeMonitor_SelfTest % 0x7Fu) + 1u);
        (void)Rte_Write_PpSelfTestRequest_code(SwcNodeMonitor_SelfTest);
        SwcNodeMonitor_Log1("self test request", "number", (sint32)SwcNodeMonitor_SelfTest);
    }
    if (SwcNodeMonitor_Cycle >= 30000u)
    {
        SwcNodeMonitor_Cycle = 0u;
    }
}

/***********************************************************************************************************************
 *  END OF FILE: SwcNodeMonitor.c
 **********************************************************************************************************************/
