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
 * \file SwcSender.c
 * \brief Application software component 'SwcSender' on SENDER — the commanding side.
 *
 * SwcSender_Step (TimingEvent 100 ms) works through the generated Rte API
 * (SWS_Rte_01003, no direct BSW call):
 *  - PpCommand: it writes the setpoint (uint16, 0.01 per bit) and an alive
 *    counter (+1 per cycle) every cycle, which Com sends as FrmSenderCommand
 *    0x100 every 100 ms. The setpoint takes the next value of
 *    SWCSENDER_SETPOINTS every 5 s.
 *  - RpStatus: it reads RECEIVER's actual value (uint16, 0.01 per bit) and alive
 *    counter of FrmReceiverStatus 0x200. The port carries an aliveTimeout of
 *    0.5 s, so the Rte reports a value older than that with the overlay error
 *    RTE_E_MAX_AGE_EXCEEDED (SWS_Rte_02703).
 * It reports when RECEIVER's actual value reaches the setpoint and how long that
 * took (from the setpoint change, or from RECEIVER's status coming back), and
 * when FrmReceiverStatus stays away (timeout) or comes back.
 *
 * Logging goes through the Log and Trace service port RpDltLog
 * (SWS_Dlt_00644): one line per event, and one status line every second. The
 * Dlt hands every frame to the vECU console, which prints it as one line.
 */

#include "SwcSender.h"
#include "Rte_SwcSender.h"
#include "PRTE_DltArg.h"

/* "SWCS" / "CTRL": the DltSwcApplicationId and DltSwcContextId of the DltSwc
 * container that configures the Log and Trace service port of this component. */
#define SWCSENDER_DLT_APP_ID         (0x53574353u)
#define SWCSENDER_DLT_CONTEXT_ID     (0x4354524Cu)

/* Longest text argument of a log line. */
#define SWCSENDER_LOG_TEXT_MAX       (48u)

/* Milliseconds of one step cycle. */
#define SWCSENDER_CYCLE_MS           (100u)

/* The state of RECEIVER's status input, as last reported. */
#define SWCSENDER_INPUT_VALID            (0u)
#define SWCSENDER_INPUT_COM_STOPPED      (1u)
#define SWCSENDER_INPUT_NO_FRAME         (2u)
#define SWCSENDER_INPUT_TIMEOUT          (3u)
#define SWCSENDER_INPUT_NOT_EVALUATED    (0xFFu)

/** One log line under construction: the verbose argument list of the message. */
typedef struct
{
    Dlt_MessagePayloadType Buffer;
    PRTE_DltArgBuilderType Args;
} SwcSender_LogType;

static const uint16 SwcSender_Setpoints[SWCSENDER_SETPOINT_COUNT] = SWCSENDER_SETPOINTS;

static uint8 SwcSender_SetpointIndex = 0u;
static uint16 SwcSender_Setpoint = 0u;
static uint8 SwcSender_SetpointCycle = 0u;
static uint16 SwcSender_FollowCycles = 0u;
static boolean SwcSender_Reached = FALSE;
static uint8 SwcSender_Alive = 0u;
static uint8 SwcSender_InputState = SWCSENDER_INPUT_NOT_EVALUATED;
static boolean SwcSender_FrameSeen = FALSE;
static uint8 SwcSender_LastAlive = 0u;
static uint16 SwcSender_Actual = 0u;
static uint8 SwcSender_StatusCycle = 0u;

#define SwcSender_START_SEC_CODE
#include "SwcSender_MemMap.h"

/** Appends one text argument (the text is copied into the uint8 form the
 *  argument builder takes; no libc in component code). */
static void SwcSender_LogText(SwcSender_LogType *log, const char *text)
{
    uint8 bytes[SWCSENDER_LOG_TEXT_MAX];
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < SWCSENDER_LOG_TEXT_MAX))
    {
        bytes[length] = (uint8)text[length];
        length++;
    }
    (void)PRTE_DltArg_AddString(&log->Args, bytes, length);
}

/** Starts a log line with its leading text. */
static void SwcSender_LogBegin(SwcSender_LogType *log, const char *text)
{
    PRTE_DltArg_Begin(&log->Args, log->Buffer, (uint16)sizeof(log->Buffer));
    SwcSender_LogText(log, text);
}

/** Appends a number as a signed 32-bit argument. */
static void SwcSender_LogNumber(SwcSender_LogType *log, sint32 value)
{
    (void)PRTE_DltArg_AddSint32(&log->Args, value);
}

/** Appends a named value: the name as a text argument, the value as a number. */
static void SwcSender_LogValue(SwcSender_LogType *log, const char *name, sint32 value)
{
    SwcSender_LogText(log, name);
    SwcSender_LogNumber(log, value);
}

/** Sends the line through the Log and Trace service port. */
static void SwcSender_LogSend(SwcSender_LogType *log, Dlt_MessageLogLevelType level)
{
    Dlt_MessageLogInfoType logInfo;

    logInfo.argCount = log->Args.ArgCount;
    logInfo.logLevel = level;
    logInfo.options = 0u;
    logInfo.contextId = SWCSENDER_DLT_CONTEXT_ID;
    logInfo.appId = SWCSENDER_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, log->Buffer, log->Args.Length);
}

/** The text that names a state of RECEIVER's status input. */
static const char *SwcSender_InputText(uint8 state)
{
    const char *text;

    switch (state)
    {
    case SWCSENDER_INPUT_VALID:
        text = "status of RECEIVER received";
        break;
    case SWCSENDER_INPUT_COM_STOPPED:
        text = "status invalid: communication stopped";
        break;
    case SWCSENDER_INPUT_NO_FRAME:
        text = "status invalid: no FrmReceiverStatus yet";
        break;
    default:
        text = "status invalid: FrmReceiverStatus timeout";
        break;
    }
    return text;
}

/** Judges RECEIVER's status input: the Rte status first, then whether a frame
 *  arrived. A frame is recognized by a change of the alive counter, or by the
 *  end of a timeout: the Rte clears the outdated state only when the signal is
 *  received again (SWS_Rte_08004). */
static uint8 SwcSender_JudgeInput(Std_ReturnType status, uint8 alive)
{
    uint8 state;

    if (Rte_IsInfrastructureError(status))
    {
        state = SWCSENDER_INPUT_COM_STOPPED;
    }
    else if (Rte_HasOverlayedError(status))
    {
        state = SWCSENDER_INPUT_TIMEOUT;
    }
    else
    {
        if ((alive != SwcSender_LastAlive) || (SwcSender_InputState == SWCSENDER_INPUT_TIMEOUT))
        {
            SwcSender_FrameSeen = TRUE;
        }
        state = (SwcSender_FrameSeen == FALSE) ? SWCSENDER_INPUT_NO_FRAME : SWCSENDER_INPUT_VALID;
    }
    SwcSender_LastAlive = alive;
    return state;
}

/** Takes the next setpoint of the table every SWCSENDER_SETPOINT_CYCLES cycles. */
static void SwcSender_UpdateSetpoint(void)
{
    SwcSender_LogType log;

    SwcSender_SetpointCycle++;
    if (SwcSender_SetpointCycle >= SWCSENDER_SETPOINT_CYCLES)
    {
        SwcSender_SetpointCycle = 0u;
        SwcSender_SetpointIndex = (uint8)((SwcSender_SetpointIndex + 1u) % SWCSENDER_SETPOINT_COUNT);
        SwcSender_Setpoint = SwcSender_Setpoints[SwcSender_SetpointIndex];
        SwcSender_FollowCycles = 0u;
        SwcSender_Reached = FALSE;

        SwcSender_LogBegin(&log, "setpoint changed to");
        SwcSender_LogNumber(&log, (sint32)SwcSender_Setpoint);
        SwcSender_LogSend(&log, DLT_LOG_INFO);
    }
}

/** Entry point of RunnableEntity 'SwcSender_Init' (InitEvent, once from Rte_Start). */
FUNC(void, RTE_APPL_CODE) SwcSender_Init(void)
{
    SwcSender_LogType log;

    SwcSender_SetpointIndex = 0u;
    SwcSender_Setpoint = SwcSender_Setpoints[0];
    SwcSender_SetpointCycle = 0u;
    SwcSender_FollowCycles = 0u;
    SwcSender_Reached = FALSE;
    SwcSender_Alive = 0u;
    SwcSender_InputState = SWCSENDER_INPUT_NOT_EVALUATED;
    SwcSender_FrameSeen = FALSE;
    SwcSender_LastAlive = 0u;
    SwcSender_Actual = 0u;
    SwcSender_StatusCycle = 0u;

    SwcSender_LogBegin(&log, "SwcSender started");
    SwcSender_LogValue(&log, "setpoint", (sint32)SwcSender_Setpoint);
    SwcSender_LogValue(&log, "hold ms", (sint32)(SWCSENDER_SETPOINT_CYCLES * SWCSENDER_CYCLE_MS));
    SwcSender_LogSend(&log, DLT_LOG_INFO);
}

/** Entry point of RunnableEntity 'SwcSender_Step' (TimingEvent 100 ms). */
FUNC(void, RTE_APPL_CODE) SwcSender_Step(void)
{
    uint16 actual = 0u;
    uint8 alive = 0u;
    Std_ReturnType actualStatus = Rte_Read_RpStatus_actual(&actual);
    Std_ReturnType aliveStatus = Rte_Read_RpStatus_alive(&alive);
    uint8 state;
    boolean valid;
    SwcSender_LogType log;

    /* The command: written every cycle, Com sends the I-PDU periodically.
     * Before the communication runs the write is refused (RTE_E_COM_STOPPED)
     * and the next cycle writes again. */
    SwcSender_UpdateSetpoint();
    SwcSender_Alive++;
    (void)Rte_Write_PpCommand_setpoint(SwcSender_Setpoint);
    (void)Rte_Write_PpCommand_alive(SwcSender_Alive);

    /* RECEIVER's status: both signals ride one frame, a status of either one names the frame. */
    state = SwcSender_JudgeInput((actualStatus != RTE_E_OK) ? actualStatus : aliveStatus, alive);
    valid = (state == SWCSENDER_INPUT_VALID) ? TRUE : FALSE;
    if (valid != FALSE)
    {
        SwcSender_Actual = actual;
    }
    if (state != SwcSender_InputState)
    {
        SwcSender_LogBegin(&log, SwcSender_InputText(state));
        if (valid != FALSE)
        {
            SwcSender_LogValue(&log, "actual", (sint32)actual);
            /* The status is back (or here for the first time): judge the following anew,
             * timed from now. */
            SwcSender_FollowCycles = 0u;
            SwcSender_Reached = FALSE;
        }
        SwcSender_LogSend(&log, (valid != FALSE) ? DLT_LOG_INFO : DLT_LOG_WARN);
        SwcSender_InputState = state;
    }

    /* Has RECEIVER's actual value followed the setpoint? */
    if (SwcSender_Reached == FALSE)
    {
        if (SwcSender_FollowCycles < 0xFFFFu)
        {
            SwcSender_FollowCycles++;
        }
        if ((valid != FALSE) && (actual == SwcSender_Setpoint))
        {
            SwcSender_Reached = TRUE;
            SwcSender_LogBegin(&log, "actual reached setpoint");
            SwcSender_LogNumber(&log, (sint32)SwcSender_Setpoint);
            SwcSender_LogValue(&log, "after ms", (sint32)SwcSender_FollowCycles * (sint32)SWCSENDER_CYCLE_MS);
            SwcSender_LogSend(&log, DLT_LOG_INFO);
        }
    }

    SwcSender_StatusCycle++;
    if (SwcSender_StatusCycle >= SWCSENDER_STATUS_CYCLES)
    {
        SwcSender_StatusCycle = 0u;
        SwcSender_LogBegin(&log, "status");
        SwcSender_LogValue(&log, "setpoint", (sint32)SwcSender_Setpoint);
        SwcSender_LogValue(&log, "actual", (sint32)SwcSender_Actual);
        SwcSender_LogValue(&log, "valid", (valid != FALSE) ? 1 : 0);
        SwcSender_LogSend(&log, DLT_LOG_INFO);
    }
}

#define SwcSender_STOP_SEC_CODE
#include "SwcSender_MemMap.h"

/***********************************************************************************************************************
 *  END OF FILE: SwcSender.c
 **********************************************************************************************************************/
