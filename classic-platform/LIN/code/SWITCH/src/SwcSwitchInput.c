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
 * \file SwcSwitchInput.c
 * \brief Application software component 'SwcSwitchInput' on SWITCH — the light switch panel, read on SWITCH.
 *
 * The switch is simulated: the position moves OFF (0), DOOR (1), ON (2) every 5 s, as a person
 * turning it would. SwcSwitchInput_Step (TimingEvent 10 ms):
 *  - PpSwitchPosition: the position, written every cycle (FrmSwitchStatus 0x20, polled by BCM).
 *  - PpButtonEvent: at each change of the position the code 0x10 + position, written once: the
 *    signal is TRIGGERED, so SWITCH answers the header of the event-triggered frame FrmBodyEvent
 *    0x30 with FrmSwitchEvent 0x31 (its PID in byte 0) once.
 *  - PpDimRequest: while the switch is ON, after 2.5 s a dim request of 60 % straight to LAMP
 *    (FrmSwitchToLamp 0x22, a frame between two slaves); 0 otherwise.
 *
 * Logging goes through the Log and Trace service port RpDltLog
 * (SWS_Dlt_00644): one line per event. The Dlt hands every frame to the vECU
 * console, which prints it as one line.
 */

#include "SwcSwitchInput.h"
#include "Rte_SwcSwitchInput.h"
#include "PRTE_DltArg.h"

/* "SWIN" / "LITE": the DltSwcApplicationId and DltSwcContextId of the DltSwc
 * container that configures the Log and Trace service port of this component. */
#define SWCSWITCHINPUT_DLT_APP_ID         (0x5357494Eu)
#define SWCSWITCHINPUT_DLT_CONTEXT_ID     (0x4C495445u)

/* Longest text argument of a log line. */
#define SWCSWITCHINPUT_LOG_TEXT_MAX       (48u)

/** One log line under construction: the verbose argument list of the message. */
typedef struct
{
    Dlt_MessagePayloadType Buffer;
    PRTE_DltArgBuilderType Args;
} SwcSwitchInput_LogType;

static uint8 SwcSwitchInput_Position = 0u;
static uint16 SwcSwitchInput_Cycle = 0u;
static uint8 SwcSwitchInput_Dim = 0u;

/** Appends one text argument (the text is copied into the uint8 form the
 *  argument builder takes; no libc in component code). */
static void SwcSwitchInput_LogText(SwcSwitchInput_LogType *log, const char *text)
{
    uint8 bytes[SWCSWITCHINPUT_LOG_TEXT_MAX];
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < SWCSWITCHINPUT_LOG_TEXT_MAX))
    {
        bytes[length] = (uint8)text[length];
        length++;
    }
    (void)PRTE_DltArg_AddString(&log->Args, bytes, length);
}

/** Starts a log line with its leading text. */
static void SwcSwitchInput_LogBegin(SwcSwitchInput_LogType *log, const char *text)
{
    PRTE_DltArg_Begin(&log->Args, log->Buffer, (uint16)sizeof(log->Buffer));
    SwcSwitchInput_LogText(log, text);
}

/** Appends a named value: the name as a text argument, the value as a number. */
static void SwcSwitchInput_LogValue(SwcSwitchInput_LogType *log, const char *name, sint32 value)
{
    SwcSwitchInput_LogText(log, name);
    (void)PRTE_DltArg_AddSint32(&log->Args, value);
}

/** Sends the line through the Log and Trace service port. */
static void SwcSwitchInput_LogSend(SwcSwitchInput_LogType *log, Dlt_MessageLogLevelType level)
{
    Dlt_MessageLogInfoType logInfo;

    logInfo.argCount = log->Args.ArgCount;
    logInfo.logLevel = level;
    logInfo.options = 0u;
    logInfo.contextId = SWCSWITCHINPUT_DLT_CONTEXT_ID;
    logInfo.appId = SWCSWITCHINPUT_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, log->Buffer, log->Args.Length);
}

/** One line: a text and one named value. */
static void SwcSwitchInput_Log1(const char *text, const char *name, sint32 value)
{
    SwcSwitchInput_LogType log;

    SwcSwitchInput_LogBegin(&log, text);
    SwcSwitchInput_LogValue(&log, name, value);
    SwcSwitchInput_LogSend(&log, DLT_LOG_INFO);
}

/** Entry point of RunnableEntity 'SwcSwitchInput_Init' (InitEvent, once from Rte_Start). */
FUNC(void, RTE_APPL_CODE) SwcSwitchInput_Init(void)
{
    SwcSwitchInput_LogType log;

    SwcSwitchInput_Position = 0u;
    SwcSwitchInput_Cycle = 0u;
    SwcSwitchInput_Dim = 0u;
    SwcSwitchInput_LogBegin(&log, "SwcSwitchInput started");
    SwcSwitchInput_LogValue(&log, "ms per position", (sint32)SWCSWITCHINPUT_POSITION_CYCLES * 10);
    SwcSwitchInput_LogSend(&log, DLT_LOG_INFO);
}

/** Entry point of RunnableEntity 'SwcSwitchInput_Step' (TimingEvent 10 ms). */
FUNC(void, RTE_APPL_CODE) SwcSwitchInput_Step(void)
{
    uint8 dim;
    SwcSwitchInput_LogType log;

    SwcSwitchInput_Cycle++;
    if (SwcSwitchInput_Cycle >= SWCSWITCHINPUT_POSITION_CYCLES)
    {
        uint8 code;

        SwcSwitchInput_Cycle = 0u;
        SwcSwitchInput_Position = (uint8)((SwcSwitchInput_Position + 1u) % 3u);
        code = (uint8)(0x10u + SwcSwitchInput_Position);
        (void)Rte_Write_PpButtonEvent_code(code);
        SwcSwitchInput_LogBegin(&log, "switch turned");
        SwcSwitchInput_LogValue(&log, "position", (sint32)SwcSwitchInput_Position);
        SwcSwitchInput_LogValue(&log, "button event", (sint32)code);
        SwcSwitchInput_LogSend(&log, DLT_LOG_INFO);
    }
    (void)Rte_Write_PpSwitchPosition_position(SwcSwitchInput_Position);

    dim = ((SwcSwitchInput_Position == 2u) && (SwcSwitchInput_Cycle >= SWCSWITCHINPUT_DIM_AFTER_CYCLES))
              ? SWCSWITCHINPUT_DIM_LEVEL
              : 0u;
    if (dim != SwcSwitchInput_Dim)
    {
        SwcSwitchInput_Dim = dim;
        SwcSwitchInput_Log1("dim request to LAMP", "level", (sint32)dim);
    }
    (void)Rte_Write_PpDimRequest_level(dim);
}

/***********************************************************************************************************************
 *  END OF FILE: SwcSwitchInput.c
 **********************************************************************************************************************/
