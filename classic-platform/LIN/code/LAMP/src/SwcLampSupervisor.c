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
 * \file SwcLampSupervisor.c
 * \brief Application software component 'SwcLampSupervisor' on LAMP — the self test of the dome lamp on LAMP.
 *
 * SwcLampSupervisor_Step (TimingEvent 10 ms) works through the generated Rte API:
 *  - RpSelfTestRequest: the number of the self test BCM asks for (FrmSelfTestRequest 0x12, sent
 *    in the sporadic slot only when BCM writes it). A new number starts a self test.
 *  - PpLampFault: 200 ms later the result, 0x80 + the number, written once: the signal is
 *    TRIGGERED, so LAMP answers the header of the event-triggered frame FrmBodyEvent 0x30 with
 *    FrmLampEvent 0x32 once.
 * It reports each request and each result.
 *
 * Logging goes through the Log and Trace service port RpDltLog
 * (SWS_Dlt_00644): one line per event. The Dlt hands every frame to the vECU
 * console, which prints it as one line.
 */

#include "SwcLampSupervisor.h"
#include "Rte_SwcLampSupervisor.h"
#include "PRTE_DltArg.h"

/* "LSUP" / "LITE": the DltSwcApplicationId and DltSwcContextId of the DltSwc
 * container that configures the Log and Trace service port of this component. */
#define SWCLAMPSUPERVISOR_DLT_APP_ID         (0x4C535550u)
#define SWCLAMPSUPERVISOR_DLT_CONTEXT_ID     (0x4C495445u)

/* Longest text argument of a log line. */
#define SWCLAMPSUPERVISOR_LOG_TEXT_MAX       (48u)

/** One log line under construction: the verbose argument list of the message. */
typedef struct
{
    Dlt_MessagePayloadType Buffer;
    PRTE_DltArgBuilderType Args;
} SwcLampSupervisor_LogType;

static uint8 SwcLampSupervisor_Request = 0u;
static uint8 SwcLampSupervisor_Pending = 0u;

/** Appends one text argument (the text is copied into the uint8 form the
 *  argument builder takes; no libc in component code). */
static void SwcLampSupervisor_LogText(SwcLampSupervisor_LogType *log, const char *text)
{
    uint8 bytes[SWCLAMPSUPERVISOR_LOG_TEXT_MAX];
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < SWCLAMPSUPERVISOR_LOG_TEXT_MAX))
    {
        bytes[length] = (uint8)text[length];
        length++;
    }
    (void)PRTE_DltArg_AddString(&log->Args, bytes, length);
}

/** Starts a log line with its leading text. */
static void SwcLampSupervisor_LogBegin(SwcLampSupervisor_LogType *log, const char *text)
{
    PRTE_DltArg_Begin(&log->Args, log->Buffer, (uint16)sizeof(log->Buffer));
    SwcLampSupervisor_LogText(log, text);
}

/** Appends a named value: the name as a text argument, the value as a number. */
static void SwcLampSupervisor_LogValue(SwcLampSupervisor_LogType *log, const char *name, sint32 value)
{
    SwcLampSupervisor_LogText(log, name);
    (void)PRTE_DltArg_AddSint32(&log->Args, value);
}

/** Sends the line through the Log and Trace service port. */
static void SwcLampSupervisor_LogSend(SwcLampSupervisor_LogType *log, Dlt_MessageLogLevelType level)
{
    Dlt_MessageLogInfoType logInfo;

    logInfo.argCount = log->Args.ArgCount;
    logInfo.logLevel = level;
    logInfo.options = 0u;
    logInfo.contextId = SWCLAMPSUPERVISOR_DLT_CONTEXT_ID;
    logInfo.appId = SWCLAMPSUPERVISOR_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, log->Buffer, log->Args.Length);
}

/** One line: a text and one named value. */
static void SwcLampSupervisor_Log1(const char *text, const char *name, sint32 value)
{
    SwcLampSupervisor_LogType log;

    SwcLampSupervisor_LogBegin(&log, text);
    SwcLampSupervisor_LogValue(&log, name, value);
    SwcLampSupervisor_LogSend(&log, DLT_LOG_INFO);
}

/** Entry point of RunnableEntity 'SwcLampSupervisor_Init' (InitEvent, once from Rte_Start). */
FUNC(void, RTE_APPL_CODE) SwcLampSupervisor_Init(void)
{
    SwcLampSupervisor_LogType log;

    SwcLampSupervisor_Request = 0u;
    SwcLampSupervisor_Pending = 0u;
    SwcLampSupervisor_LogBegin(&log, "SwcLampSupervisor started");
    SwcLampSupervisor_LogSend(&log, DLT_LOG_INFO);
}

/** Entry point of RunnableEntity 'SwcLampSupervisor_Step' (TimingEvent 10 ms). */
FUNC(void, RTE_APPL_CODE) SwcLampSupervisor_Step(void)
{
    uint8 request = 0u;

    (void)Rte_Read_RpSelfTestRequest_code(&request);
    if ((request != 0u) && (request != SwcLampSupervisor_Request))
    {
        SwcLampSupervisor_Request = request;
        SwcLampSupervisor_Pending = SWCLAMPSUPERVISOR_TEST_CYCLES;
        SwcLampSupervisor_Log1("self test requested by BCM", "number", (sint32)request);
    }
    if (SwcLampSupervisor_Pending > 0u)
    {
        SwcLampSupervisor_Pending--;
        if (SwcLampSupervisor_Pending == 0u)
        {
            uint8 result = (uint8)(SWCLAMPSUPERVISOR_RESULT_BIT | (SwcLampSupervisor_Request & 0x7Fu));

            (void)Rte_Write_PpLampFault_code(result);
            SwcLampSupervisor_Log1("self test done, result event", "code", (sint32)result);
        }
    }
}

/***********************************************************************************************************************
 *  END OF FILE: SwcLampSupervisor.c
 **********************************************************************************************************************/
