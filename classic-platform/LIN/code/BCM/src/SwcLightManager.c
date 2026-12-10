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
 * \file SwcLightManager.c
 * \brief Application software component 'SwcLightManager' on BCM — the light mode of the car body, decided on BCM.
 *
 * SwcLightManager_Step (TimingEvent 10 ms) works through the generated Rte API
 * (SWS_Rte_01003, no direct BSW call):
 *  - RpSwitchPosition: the position of the light switch on SWITCH (FrmSwitchStatus 0x20,
 *    0 OFF, 1 DOOR, 2 ON).
 *  - PpLightCommand: the light mode follows the position; it is written every cycle with a
 *    counter (+1 per cycle), and the LinIf of BCM sends FrmLightCommand 0x10 in its slot of the
 *    schedule table NormalTable.
 *  - RpLampBrightness: the brightness LAMP reports (FrmLampStatus 0x21).
 * It reports each change of the switch position and of the light mode, and a status line every
 * second (position, mode, brightness).
 *
 * Logging goes through the Log and Trace service port RpDltLog
 * (SWS_Dlt_00644): one line per event. The Dlt hands every frame to the vECU
 * console, which prints it as one line.
 */

#include "SwcLightManager.h"
#include "Rte_SwcLightManager.h"
#include "PRTE_DltArg.h"

/* "LMGR" / "LITE": the DltSwcApplicationId and DltSwcContextId of the DltSwc
 * container that configures the Log and Trace service port of this component. */
#define SWCLIGHTMANAGER_DLT_APP_ID         (0x4C4D4752u)
#define SWCLIGHTMANAGER_DLT_CONTEXT_ID     (0x4C495445u)

/* Longest text argument of a log line. */
#define SWCLIGHTMANAGER_LOG_TEXT_MAX       (48u)

/** One log line under construction: the verbose argument list of the message. */
typedef struct
{
    Dlt_MessagePayloadType Buffer;
    PRTE_DltArgBuilderType Args;
} SwcLightManager_LogType;

static uint8 SwcLightManager_Position = 0xFFu;
static uint8 SwcLightManager_Mode = 0u;
static uint8 SwcLightManager_Counter = 0u;
static uint8 SwcLightManager_StatusCycle = 0u;

/** Appends one text argument (the text is copied into the uint8 form the
 *  argument builder takes; no libc in component code). */
static void SwcLightManager_LogText(SwcLightManager_LogType *log, const char *text)
{
    uint8 bytes[SWCLIGHTMANAGER_LOG_TEXT_MAX];
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < SWCLIGHTMANAGER_LOG_TEXT_MAX))
    {
        bytes[length] = (uint8)text[length];
        length++;
    }
    (void)PRTE_DltArg_AddString(&log->Args, bytes, length);
}

/** Starts a log line with its leading text. */
static void SwcLightManager_LogBegin(SwcLightManager_LogType *log, const char *text)
{
    PRTE_DltArg_Begin(&log->Args, log->Buffer, (uint16)sizeof(log->Buffer));
    SwcLightManager_LogText(log, text);
}

/** Appends a named value: the name as a text argument, the value as a number. */
static void SwcLightManager_LogValue(SwcLightManager_LogType *log, const char *name, sint32 value)
{
    SwcLightManager_LogText(log, name);
    (void)PRTE_DltArg_AddSint32(&log->Args, value);
}

/** Sends the line through the Log and Trace service port. */
static void SwcLightManager_LogSend(SwcLightManager_LogType *log, Dlt_MessageLogLevelType level)
{
    Dlt_MessageLogInfoType logInfo;

    logInfo.argCount = log->Args.ArgCount;
    logInfo.logLevel = level;
    logInfo.options = 0u;
    logInfo.contextId = SWCLIGHTMANAGER_DLT_CONTEXT_ID;
    logInfo.appId = SWCLIGHTMANAGER_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, log->Buffer, log->Args.Length);
}


/** Entry point of RunnableEntity 'SwcLightManager_Init' (InitEvent, once from Rte_Start). */
FUNC(void, RTE_APPL_CODE) SwcLightManager_Init(void)
{
    SwcLightManager_LogType log;

    SwcLightManager_Position = 0xFFu;
    SwcLightManager_Mode = 0u;
    SwcLightManager_Counter = 0u;
    SwcLightManager_StatusCycle = 0u;
    SwcLightManager_LogBegin(&log, "SwcLightManager started");
    SwcLightManager_LogSend(&log, DLT_LOG_INFO);
}

/** Entry point of RunnableEntity 'SwcLightManager_Step' (TimingEvent 10 ms). */
FUNC(void, RTE_APPL_CODE) SwcLightManager_Step(void)
{
    uint8 position = 0u;
    uint8 brightness = 0u;
    SwcLightManager_LogType log;

    (void)Rte_Read_RpSwitchPosition_position(&position);
    (void)Rte_Read_RpLampBrightness_brightness(&brightness);
    if (position != SwcLightManager_Position)
    {
        SwcLightManager_Position = position;
        SwcLightManager_Mode = (position <= 2u) ? position : 0u;
        SwcLightManager_LogBegin(&log, "switch position of SWITCH");
        SwcLightManager_LogValue(&log, "position", (sint32)position);
        SwcLightManager_LogValue(&log, "light mode", (sint32)SwcLightManager_Mode);
        SwcLightManager_LogSend(&log, DLT_LOG_INFO);
    }
    SwcLightManager_Counter++;
    (void)Rte_Write_PpLightCommand_mode(SwcLightManager_Mode);
    (void)Rte_Write_PpLightCommand_counter(SwcLightManager_Counter);

    SwcLightManager_StatusCycle++;
    if (SwcLightManager_StatusCycle >= SWCLIGHTMANAGER_STATUS_CYCLES)
    {
        SwcLightManager_StatusCycle = 0u;
        SwcLightManager_LogBegin(&log, "status");
        SwcLightManager_LogValue(&log, "position", (sint32)position);
        SwcLightManager_LogValue(&log, "mode", (sint32)SwcLightManager_Mode);
        SwcLightManager_LogValue(&log, "brightness of LAMP", (sint32)brightness);
        SwcLightManager_LogSend(&log, DLT_LOG_INFO);
    }
}

/***********************************************************************************************************************
 *  END OF FILE: SwcLightManager.c
 **********************************************************************************************************************/
