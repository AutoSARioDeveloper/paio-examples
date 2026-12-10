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
 * \file Processor.c
 * \brief Application software component 'Processor' — the filter stage.
 *
 * Processor_Step (TimingEvent 100 ms, after Sensor_Step on the same task)
 * reads the calibrated sensor value and its validity through RpSensorData and
 * writes their moving average over the last eight valid samples through
 * PpProcessedData. The average is valid once the window holds four samples;
 * an invalid input empties the window, so the average restarts from fresh
 * samples when the input comes back.
 *
 * Logging goes through the Log and Trace service port RpDltLog
 * (SWS_Dlt_00644): one line when the validity of the average changes, and one
 * status line every second.
 */

#include "Processor.h"
#include "Rte_Processor.h"
#include "PRTE_DltArg.h"

/* "PROC" / "DATA": the DltSwcApplicationId and DltSwcContextId of the DltSwc
 * container that configures the Log and Trace service port of this component. */
#define PROCESSOR_DLT_APP_ID        (0x50524F43u)
#define PROCESSOR_DLT_CONTEXT_ID    (0x44415441u)

/* Longest text argument of a log line. */
#define PROCESSOR_LOG_TEXT_MAX      (48u)

/** One log line under construction: the verbose argument list of the message. */
typedef struct
{
    Dlt_MessagePayloadType Buffer;
    PRTE_DltArgBuilderType Args;
} Processor_LogType;

static sint16 Processor_Window[PROCESSOR_WINDOW_SAMPLES];
static uint8 Processor_Count = 0u;
static uint8 Processor_Next = 0u;
static sint32 Processor_Sum = 0;
static sint16 Processor_Average = 0;
static boolean Processor_Valid = FALSE;
static uint8 Processor_StatusCycle = 0u;

#define Processor_START_SEC_CODE
#include "Processor_MemMap.h"

/** Appends one text argument (the text is copied into the uint8 form the
 *  argument builder takes; no libc in component code). */
static void Processor_LogText(Processor_LogType *log, const char *text)
{
    uint8 bytes[PROCESSOR_LOG_TEXT_MAX];
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < PROCESSOR_LOG_TEXT_MAX))
    {
        bytes[length] = (uint8)text[length];
        length++;
    }
    (void)PRTE_DltArg_AddString(&log->Args, bytes, length);
}

/** Starts a log line with its leading text. */
static void Processor_LogBegin(Processor_LogType *log, const char *text)
{
    PRTE_DltArg_Begin(&log->Args, log->Buffer, (uint16)sizeof(log->Buffer));
    Processor_LogText(log, text);
}

/** Appends a named value: the name as a text argument, the value as a signed
 *  32-bit argument. */
static void Processor_LogValue(Processor_LogType *log, const char *name, sint32 value)
{
    Processor_LogText(log, name);
    (void)PRTE_DltArg_AddSint32(&log->Args, value);
}

/** Sends the line through the Log and Trace service port. */
static void Processor_LogSend(Processor_LogType *log, Dlt_MessageLogLevelType level)
{
    Dlt_MessageLogInfoType logInfo;

    logInfo.argCount = log->Args.ArgCount;
    logInfo.logLevel = level;
    logInfo.options = 0u;
    logInfo.contextId = PROCESSOR_DLT_CONTEXT_ID;
    logInfo.appId = PROCESSOR_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, log->Buffer, log->Args.Length);
}

/** Empties the moving-average window. */
static void Processor_ClearWindow(void)
{
    uint8 index;

    for (index = 0u; index < PROCESSOR_WINDOW_SAMPLES; index++)
    {
        Processor_Window[index] = 0;
    }
    Processor_Count = 0u;
    Processor_Next = 0u;
    Processor_Sum = 0;
}

/** Puts one sample into the window, the oldest one leaving a full window. */
static void Processor_AddSample(sint16 sample)
{
    if (Processor_Count == PROCESSOR_WINDOW_SAMPLES)
    {
        Processor_Sum -= (sint32)Processor_Window[Processor_Next];
    }
    else
    {
        Processor_Count++;
    }
    Processor_Window[Processor_Next] = sample;
    Processor_Sum += (sint32)sample;
    Processor_Next = (uint8)((Processor_Next + 1u) % PROCESSOR_WINDOW_SAMPLES);
}

/** Entry point of RunnableEntity 'Processor_Init' (InitEvent, once from Rte_Start). */
FUNC(void, RTE_APPL_CODE) Processor_Init(void)
{
    Processor_LogType log;

    Processor_ClearWindow();
    Processor_Average = 0;
    Processor_Valid = FALSE;
    Processor_StatusCycle = 0u;

    Processor_LogBegin(&log, "Processor started");
    Processor_LogValue(&log, "window", (sint32)PROCESSOR_WINDOW_SAMPLES);
    Processor_LogValue(&log, "minimum", (sint32)PROCESSOR_MIN_SAMPLES);
    Processor_LogSend(&log, DLT_LOG_INFO);
}

/** Entry point of RunnableEntity 'Processor_Step' (TimingEvent 100 ms). */
FUNC(void, RTE_APPL_CODE) Processor_Step(void)
{
    sint16 value = 0;
    boolean inputValid = FALSE;
    boolean valid;
    Processor_LogType log;

    (void)Rte_Read_RpSensorData_value(&value);
    (void)Rte_Read_RpSensorData_valid(&inputValid);

    if (inputValid != FALSE)
    {
        Processor_AddSample(value);
    }
    else
    {
        Processor_ClearWindow();
    }

    valid = (Processor_Count >= PROCESSOR_MIN_SAMPLES) ? TRUE : FALSE;
    if (valid != FALSE)
    {
        Processor_Average = (sint16)(Processor_Sum / (sint32)Processor_Count);
    }

    (void)Rte_Write_PpProcessedData_average(Processor_Average);
    (void)Rte_Write_PpProcessedData_valid(valid);

    if (valid != Processor_Valid)
    {
        if (valid != FALSE)
        {
            Processor_LogBegin(&log, "average valid");
            Processor_LogValue(&log, "average", (sint32)Processor_Average);
            Processor_LogValue(&log, "samples", (sint32)Processor_Count);
            Processor_LogSend(&log, DLT_LOG_INFO);
        }
        else
        {
            Processor_LogBegin(&log, "average invalid: sensor value invalid");
            Processor_LogSend(&log, DLT_LOG_WARN);
        }
        Processor_Valid = valid;
    }

    Processor_StatusCycle++;
    if (Processor_StatusCycle >= PROCESSOR_STATUS_CYCLES)
    {
        Processor_StatusCycle = 0u;
        Processor_LogBegin(&log, "status");
        Processor_LogValue(&log, "input", (sint32)value);
        Processor_LogValue(&log, "average", (sint32)Processor_Average);
        Processor_LogValue(&log, "samples", (sint32)Processor_Count);
        Processor_LogValue(&log, "valid", (valid != FALSE) ? 1 : 0);
        Processor_LogSend(&log, DLT_LOG_INFO);
    }
}

#define Processor_STOP_SEC_CODE
#include "Processor_MemMap.h"

/***********************************************************************************************************************
 *  END OF FILE: Processor.c
 **********************************************************************************************************************/
