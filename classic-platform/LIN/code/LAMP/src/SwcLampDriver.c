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
 * \file SwcLampDriver.c
 * \brief Application software component 'SwcLampDriver' on LAMP — the dome lamp, driven on LAMP.
 *
 * SwcLampDriver_Step (TimingEvent 10 ms) works through the generated Rte API:
 *  - RpLightCommand: the light mode of BCM (FrmLightCommand 0x10): OFF 0 %, DOOR 30 %, ON 100 %.
 *  - RpDimRequest: a dim request straight from SWITCH (FrmSwitchToLamp 0x22): while the mode is
 *    ON and the request is not 0, the lamp goes to the requested level instead.
 *  - PpLampBrightness: the brightness moves 1 % per cycle toward the target and is written every
 *    cycle (FrmLampStatus 0x21, polled by BCM).
 * It reports each new target and when the brightness reaches it, with the time it took.
 *
 * Logging goes through the Log and Trace service port RpDltLog
 * (SWS_Dlt_00644): one line per event. The Dlt hands every frame to the vECU
 * console, which prints it as one line.
 */

#include "SwcLampDriver.h"
#include "Rte_SwcLampDriver.h"
#include "PRTE_DltArg.h"

/* "LDRV" / "LITE": the DltSwcApplicationId and DltSwcContextId of the DltSwc
 * container that configures the Log and Trace service port of this component. */
#define SWCLAMPDRIVER_DLT_APP_ID         (0x4C445256u)
#define SWCLAMPDRIVER_DLT_CONTEXT_ID     (0x4C495445u)

/* Longest text argument of a log line. */
#define SWCLAMPDRIVER_LOG_TEXT_MAX       (48u)

/** One log line under construction: the verbose argument list of the message. */
typedef struct
{
    Dlt_MessagePayloadType Buffer;
    PRTE_DltArgBuilderType Args;
} SwcLampDriver_LogType;

static uint8 SwcLampDriver_Target = 0u;
static uint8 SwcLampDriver_Brightness = 0u;
static boolean SwcLampDriver_Reached = TRUE;
static uint16 SwcLampDriver_Cycles = 0u;

/** Appends one text argument (the text is copied into the uint8 form the
 *  argument builder takes; no libc in component code). */
static void SwcLampDriver_LogText(SwcLampDriver_LogType *log, const char *text)
{
    uint8 bytes[SWCLAMPDRIVER_LOG_TEXT_MAX];
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < SWCLAMPDRIVER_LOG_TEXT_MAX))
    {
        bytes[length] = (uint8)text[length];
        length++;
    }
    (void)PRTE_DltArg_AddString(&log->Args, bytes, length);
}

/** Starts a log line with its leading text. */
static void SwcLampDriver_LogBegin(SwcLampDriver_LogType *log, const char *text)
{
    PRTE_DltArg_Begin(&log->Args, log->Buffer, (uint16)sizeof(log->Buffer));
    SwcLampDriver_LogText(log, text);
}

/** Appends a named value: the name as a text argument, the value as a number. */
static void SwcLampDriver_LogValue(SwcLampDriver_LogType *log, const char *name, sint32 value)
{
    SwcLampDriver_LogText(log, name);
    (void)PRTE_DltArg_AddSint32(&log->Args, value);
}

/** Sends the line through the Log and Trace service port. */
static void SwcLampDriver_LogSend(SwcLampDriver_LogType *log, Dlt_MessageLogLevelType level)
{
    Dlt_MessageLogInfoType logInfo;

    logInfo.argCount = log->Args.ArgCount;
    logInfo.logLevel = level;
    logInfo.options = 0u;
    logInfo.contextId = SWCLAMPDRIVER_DLT_CONTEXT_ID;
    logInfo.appId = SWCLAMPDRIVER_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, log->Buffer, log->Args.Length);
}


/** The target of a light mode and a dim request. */
static uint8 SwcLampDriver_TargetOf(uint8 mode, uint8 dim)
{
    uint8 target;

    if (mode == 2u)
    {
        target = (dim != 0u) ? dim : SWCLAMPDRIVER_LEVEL_ON;
    }
    else if (mode == 1u)
    {
        target = SWCLAMPDRIVER_LEVEL_DOOR;
    }
    else
    {
        target = SWCLAMPDRIVER_LEVEL_OFF;
    }
    return target;
}

/** Entry point of RunnableEntity 'SwcLampDriver_Init' (InitEvent, once from Rte_Start). */
FUNC(void, RTE_APPL_CODE) SwcLampDriver_Init(void)
{
    SwcLampDriver_LogType log;

    SwcLampDriver_Target = 0u;
    SwcLampDriver_Brightness = 0u;
    SwcLampDriver_Reached = TRUE;
    SwcLampDriver_Cycles = 0u;
    SwcLampDriver_LogBegin(&log, "SwcLampDriver started");
    SwcLampDriver_LogSend(&log, DLT_LOG_INFO);
}

/** Entry point of RunnableEntity 'SwcLampDriver_Step' (TimingEvent 10 ms). */
FUNC(void, RTE_APPL_CODE) SwcLampDriver_Step(void)
{
    uint8 mode = 0u;
    uint8 dim = 0u;
    uint8 target;
    SwcLampDriver_LogType log;

    (void)Rte_Read_RpLightCommand_mode(&mode);
    (void)Rte_Read_RpDimRequest_level(&dim);
    target = SwcLampDriver_TargetOf(mode, dim);
    if (target != SwcLampDriver_Target)
    {
        SwcLampDriver_Target = target;
        SwcLampDriver_Reached = FALSE;
        SwcLampDriver_Cycles = 0u;
        SwcLampDriver_LogBegin(&log, "lamp target");
        SwcLampDriver_LogValue(&log, "level", (sint32)target);
        SwcLampDriver_LogValue(&log, "mode", (sint32)mode);
        SwcLampDriver_LogValue(&log, "dim", (sint32)dim);
        SwcLampDriver_LogSend(&log, DLT_LOG_INFO);
    }
    if (SwcLampDriver_Brightness < SwcLampDriver_Target)
    {
        SwcLampDriver_Brightness++;
    }
    else if (SwcLampDriver_Brightness > SwcLampDriver_Target)
    {
        SwcLampDriver_Brightness--;
    }
    else
    {
        /* at the target */
    }
    if (SwcLampDriver_Reached == FALSE)
    {
        SwcLampDriver_Cycles++;
        if (SwcLampDriver_Brightness == SwcLampDriver_Target)
        {
            SwcLampDriver_Reached = TRUE;
            SwcLampDriver_LogBegin(&log, "lamp reached its target");
            SwcLampDriver_LogValue(&log, "level", (sint32)SwcLampDriver_Target);
            SwcLampDriver_LogValue(&log, "after ms", (sint32)SwcLampDriver_Cycles * 10);
            SwcLampDriver_LogSend(&log, DLT_LOG_INFO);
        }
    }
    (void)Rte_Write_PpLampBrightness_brightness(SwcLampDriver_Brightness);
}

/***********************************************************************************************************************
 *  END OF FILE: SwcLampDriver.c
 **********************************************************************************************************************/
