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
 * \file SwcBacklight.c
 * \brief Application software component 'SwcBacklight' on SWITCH — the backlight of the switch panel on SWITCH.
 *
 * SwcBacklight_Step (TimingEvent 10 ms) works through the generated Rte API:
 *  - RpLightCommand: the light mode and counter of BCM (FrmLightCommand 0x10). A frame is
 *    recognized by a change of the counter; after SWCBACKLIGHT_SILENCE_CYCLES without one the
 *    command counts as stopped.
 *  - RpBacklightRequest: the backlight level BCM asks for (FrmBacklightRequest 0x11, sent in the
 *    sporadic slot only when BCM writes it).
 * The panel is lit at the requested level while the light mode is not OFF. It reports each new
 * light mode, each backlight request, and when the command of BCM stops and comes back.
 *
 * Logging goes through the Log and Trace service port RpDltLog
 * (SWS_Dlt_00644): one line per event. The Dlt hands every frame to the vECU
 * console, which prints it as one line.
 */

#include "SwcBacklight.h"
#include "Rte_SwcBacklight.h"
#include "PRTE_DltArg.h"

/* "BKLT" / "LITE": the DltSwcApplicationId and DltSwcContextId of the DltSwc
 * container that configures the Log and Trace service port of this component. */
#define SWCBACKLIGHT_DLT_APP_ID         (0x424B4C54u)
#define SWCBACKLIGHT_DLT_CONTEXT_ID     (0x4C495445u)

/* Longest text argument of a log line. */
#define SWCBACKLIGHT_LOG_TEXT_MAX       (48u)

/** One log line under construction: the verbose argument list of the message. */
typedef struct
{
    Dlt_MessagePayloadType Buffer;
    PRTE_DltArgBuilderType Args;
} SwcBacklight_LogType;

static uint8 SwcBacklight_Mode = 0xFFu;
static uint8 SwcBacklight_Level = 0u;
static uint8 SwcBacklight_LastCounter = 0u;
static uint8 SwcBacklight_Silence = SWCBACKLIGHT_SILENCE_CYCLES;
static boolean SwcBacklight_Running = FALSE;

/** Appends one text argument (the text is copied into the uint8 form the
 *  argument builder takes; no libc in component code). */
static void SwcBacklight_LogText(SwcBacklight_LogType *log, const char *text)
{
    uint8 bytes[SWCBACKLIGHT_LOG_TEXT_MAX];
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < SWCBACKLIGHT_LOG_TEXT_MAX))
    {
        bytes[length] = (uint8)text[length];
        length++;
    }
    (void)PRTE_DltArg_AddString(&log->Args, bytes, length);
}

/** Starts a log line with its leading text. */
static void SwcBacklight_LogBegin(SwcBacklight_LogType *log, const char *text)
{
    PRTE_DltArg_Begin(&log->Args, log->Buffer, (uint16)sizeof(log->Buffer));
    SwcBacklight_LogText(log, text);
}

/** Appends a named value: the name as a text argument, the value as a number. */
static void SwcBacklight_LogValue(SwcBacklight_LogType *log, const char *name, sint32 value)
{
    SwcBacklight_LogText(log, name);
    (void)PRTE_DltArg_AddSint32(&log->Args, value);
}

/** Sends the line through the Log and Trace service port. */
static void SwcBacklight_LogSend(SwcBacklight_LogType *log, Dlt_MessageLogLevelType level)
{
    Dlt_MessageLogInfoType logInfo;

    logInfo.argCount = log->Args.ArgCount;
    logInfo.logLevel = level;
    logInfo.options = 0u;
    logInfo.contextId = SWCBACKLIGHT_DLT_CONTEXT_ID;
    logInfo.appId = SWCBACKLIGHT_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, log->Buffer, log->Args.Length);
}

/** One line: a text and one named value. */
static void SwcBacklight_Log1(const char *text, const char *name, sint32 value)
{
    SwcBacklight_LogType log;

    SwcBacklight_LogBegin(&log, text);
    SwcBacklight_LogValue(&log, name, value);
    SwcBacklight_LogSend(&log, DLT_LOG_INFO);
}

/** Entry point of RunnableEntity 'SwcBacklight_Init' (InitEvent, once from Rte_Start). */
FUNC(void, RTE_APPL_CODE) SwcBacklight_Init(void)
{
    SwcBacklight_LogType log;

    SwcBacklight_Mode = 0xFFu;
    SwcBacklight_Level = 0u;
    SwcBacklight_LastCounter = 0u;
    SwcBacklight_Silence = SWCBACKLIGHT_SILENCE_CYCLES;
    SwcBacklight_Running = FALSE;
    SwcBacklight_LogBegin(&log, "SwcBacklight started");
    SwcBacklight_LogSend(&log, DLT_LOG_INFO);
}

/** Entry point of RunnableEntity 'SwcBacklight_Step' (TimingEvent 10 ms). */
FUNC(void, RTE_APPL_CODE) SwcBacklight_Step(void)
{
    uint8 mode = 0u;
    uint8 counter = 0u;
    uint8 level = 0u;
    boolean running;
    SwcBacklight_LogType log;

    (void)Rte_Read_RpLightCommand_mode(&mode);
    (void)Rte_Read_RpLightCommand_counter(&counter);
    (void)Rte_Read_RpBacklightRequest_level(&level);
    if (counter != SwcBacklight_LastCounter)
    {
        SwcBacklight_LastCounter = counter;
        SwcBacklight_Silence = 0u;
    }
    else if (SwcBacklight_Silence < SWCBACKLIGHT_SILENCE_CYCLES)
    {
        SwcBacklight_Silence++;
    }
    else
    {
        /* silent for longer than SWCBACKLIGHT_SILENCE_CYCLES */
    }
    running = (SwcBacklight_Silence < SWCBACKLIGHT_SILENCE_CYCLES) ? TRUE : FALSE;
    if (running != SwcBacklight_Running)
    {
        SwcBacklight_Running = running;
        SwcBacklight_LogBegin(&log, (running != FALSE) ? "light command of BCM running"
                                                       : "light command of BCM stopped");
        SwcBacklight_LogSend(&log, DLT_LOG_INFO);
    }
    if (mode != SwcBacklight_Mode)
    {
        SwcBacklight_Mode = mode;
        SwcBacklight_Log1("light mode of BCM", "mode", (sint32)mode);
    }
    if (level != SwcBacklight_Level)
    {
        SwcBacklight_Level = level;
        SwcBacklight_LogBegin(&log, "backlight request of BCM");
        SwcBacklight_LogValue(&log, "level", (sint32)level);
        SwcBacklight_LogValue(&log, "lit", (mode != 0u) ? 1 : 0);
        SwcBacklight_LogSend(&log, DLT_LOG_INFO);
    }
}

/***********************************************************************************************************************
 *  END OF FILE: SwcBacklight.c
 **********************************************************************************************************************/
