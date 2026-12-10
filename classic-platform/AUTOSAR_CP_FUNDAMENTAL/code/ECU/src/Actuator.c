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
 * \file Actuator.c
 * \brief Application software component 'Actuator' — the output stage.
 *
 * Actuator_Step (TimingEvent 100 ms, after Processor_Step on the same task)
 * reads the processed average and its validity through RpProcessedData and
 * decides the actuator state with a hysteresis: ON at 50.00 and above, OFF
 * at 45.00 and below, FAULT while the average is not valid (the safe state,
 * level 0). It writes the command through PpActuatorCommand every cycle:
 * ActuatorState, ActuatorLevel (the average while ON, else 0) and
 * ActuatorAlive (incremented every cycle), which Com sends as
 * FrmActuatorCommand 0x200 every 100 ms.
 *
 * Logging goes through the Log and Trace service port RpDltLog
 * (SWS_Dlt_00644): one line per state change, and one status line every
 * second.
 */

#include "Actuator.h"
#include "Rte_Actuator.h"
#include "PRTE_DltArg.h"

/* "ACTU" / "DATA": the DltSwcApplicationId and DltSwcContextId of the DltSwc
 * container that configures the Log and Trace service port of this component. */
#define ACTUATOR_DLT_APP_ID         (0x41435455u)
#define ACTUATOR_DLT_CONTEXT_ID     (0x44415441u)

/* Longest text argument of a log line. */
#define ACTUATOR_LOG_TEXT_MAX       (48u)

/** One log line under construction: the verbose argument list of the message. */
typedef struct
{
    Dlt_MessagePayloadType Buffer;
    PRTE_DltArgBuilderType Args;
} Actuator_LogType;

static uint8 Actuator_State = ACTUATOR_STATE_FAULT;
static sint16 Actuator_Level = 0;
static uint8 Actuator_Alive = 0u;
static uint8 Actuator_StatusCycle = 0u;

#define Actuator_START_SEC_CODE
#include "Actuator_MemMap.h"

/** Appends one text argument (the text is copied into the uint8 form the
 *  argument builder takes; no libc in component code). */
static void Actuator_LogText(Actuator_LogType *log, const char *text)
{
    uint8 bytes[ACTUATOR_LOG_TEXT_MAX];
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < ACTUATOR_LOG_TEXT_MAX))
    {
        bytes[length] = (uint8)text[length];
        length++;
    }
    (void)PRTE_DltArg_AddString(&log->Args, bytes, length);
}

/** Starts a log line with its leading text. */
static void Actuator_LogBegin(Actuator_LogType *log, const char *text)
{
    PRTE_DltArg_Begin(&log->Args, log->Buffer, (uint16)sizeof(log->Buffer));
    Actuator_LogText(log, text);
}

/** Appends a named value: the name as a text argument, the value as a signed
 *  32-bit argument. */
static void Actuator_LogValue(Actuator_LogType *log, const char *name, sint32 value)
{
    Actuator_LogText(log, name);
    (void)PRTE_DltArg_AddSint32(&log->Args, value);
}

/** Sends the line through the Log and Trace service port. */
static void Actuator_LogSend(Actuator_LogType *log, Dlt_MessageLogLevelType level)
{
    Dlt_MessageLogInfoType logInfo;

    logInfo.argCount = log->Args.ArgCount;
    logInfo.logLevel = level;
    logInfo.options = 0u;
    logInfo.contextId = ACTUATOR_DLT_CONTEXT_ID;
    logInfo.appId = ACTUATOR_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, log->Buffer, log->Args.Length);
}

/** The text that names a state. */
static const char *Actuator_StateText(uint8 state)
{
    const char *text;

    switch (state)
    {
    case ACTUATOR_STATE_OFF:
        text = "OFF";
        break;
    case ACTUATOR_STATE_ON:
        text = "ON";
        break;
    default:
        text = "FAULT";
        break;
    }
    return text;
}

/** The next state: FAULT without a valid average, else the hysteresis. Leaving
 *  FAULT the state is decided by the ON threshold alone. */
static uint8 Actuator_NextState(uint8 state, boolean valid, sint16 average)
{
    uint8 next = state;

    if (valid == FALSE)
    {
        next = ACTUATOR_STATE_FAULT;
    }
    else if (state == ACTUATOR_STATE_ON)
    {
        if (average <= ACTUATOR_OFF_THRESHOLD)
        {
            next = ACTUATOR_STATE_OFF;
        }
    }
    else
    {
        next = (average >= ACTUATOR_ON_THRESHOLD) ? ACTUATOR_STATE_ON : ACTUATOR_STATE_OFF;
    }
    return next;
}

/** Entry point of RunnableEntity 'Actuator_Init' (InitEvent, once from Rte_Start). */
FUNC(void, RTE_APPL_CODE) Actuator_Init(void)
{
    Actuator_LogType log;

    Actuator_State = ACTUATOR_STATE_FAULT;
    Actuator_Level = 0;
    Actuator_Alive = 0u;
    Actuator_StatusCycle = 0u;

    Actuator_LogBegin(&log, "Actuator started in FAULT");
    Actuator_LogValue(&log, "on", (sint32)ACTUATOR_ON_THRESHOLD);
    Actuator_LogValue(&log, "off", (sint32)ACTUATOR_OFF_THRESHOLD);
    Actuator_LogSend(&log, DLT_LOG_INFO);
}

/** Entry point of RunnableEntity 'Actuator_Step' (TimingEvent 100 ms). */
FUNC(void, RTE_APPL_CODE) Actuator_Step(void)
{
    sint16 average = 0;
    boolean valid = FALSE;
    uint8 next;
    Actuator_LogType log;

    (void)Rte_Read_RpProcessedData_average(&average);
    (void)Rte_Read_RpProcessedData_valid(&valid);

    next = Actuator_NextState(Actuator_State, valid, average);
    if (next != Actuator_State)
    {
        Actuator_LogBegin(&log, "state");
        Actuator_LogText(&log, Actuator_StateText(Actuator_State));
        Actuator_LogText(&log, "->");
        Actuator_LogText(&log, Actuator_StateText(next));
        if (valid != FALSE)
        {
            Actuator_LogValue(&log, "average", (sint32)average);
        }
        Actuator_LogSend(&log, (next == ACTUATOR_STATE_FAULT) ? DLT_LOG_WARN : DLT_LOG_INFO);
        Actuator_State = next;
    }

    Actuator_Level = (Actuator_State == ACTUATOR_STATE_ON) ? average : 0;
    Actuator_Alive++;

    /* Written every cycle: Com sends the I-PDU periodically. Before the
     * communication runs the write is refused (RTE_E_COM_STOPPED) and the
     * next cycle writes again. */
    (void)Rte_Write_PpActuatorCommand_state(Actuator_State);
    (void)Rte_Write_PpActuatorCommand_level(Actuator_Level);
    (void)Rte_Write_PpActuatorCommand_alive(Actuator_Alive);

    Actuator_StatusCycle++;
    if (Actuator_StatusCycle >= ACTUATOR_STATUS_CYCLES)
    {
        Actuator_StatusCycle = 0u;
        Actuator_LogBegin(&log, "status");
        Actuator_LogText(&log, Actuator_StateText(Actuator_State));
        Actuator_LogValue(&log, "level", (sint32)Actuator_Level);
        Actuator_LogValue(&log, "alive", (sint32)Actuator_Alive);
        Actuator_LogSend(&log, DLT_LOG_INFO);
    }
}

#define Actuator_STOP_SEC_CODE
#include "Actuator_MemMap.h"

/***********************************************************************************************************************
 *  END OF FILE: Actuator.c
 **********************************************************************************************************************/
