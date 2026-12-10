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
 * \file SwcReceiver.c
 * \brief Application software component 'SwcReceiver' on RECEIVER — the following side.
 *
 * SwcReceiver_Step (TimingEvent 100 ms) works through the generated Rte API
 * (SWS_Rte_01003, no direct BSW call):
 *  - RpCommand: it reads SENDER's setpoint (uint16, 0.01 per bit) and alive
 *    counter of FrmSenderCommand 0x100. The port carries an aliveTimeout of
 *    0.5 s, so the Rte reports a value older than that with the overlay error
 *    RTE_E_MAX_AGE_EXCEEDED (SWS_Rte_02703).
 *  - PpStatus: it writes the actual value (uint16, 0.01 per bit) and an alive
 *    counter (+1 per cycle) every cycle, which Com sends as FrmReceiverStatus
 *    0x200 every 100 ms.
 * While the command arrives the actual value moves SWCRECEIVER_STEP (1.00) per
 * cycle toward the setpoint. When the command stays away (timeout) the actual
 * value is held where it is until the command comes back.
 *
 * Logging goes through the Log and Trace service port RpDltLog
 * (SWS_Dlt_00644): one line per event, and one status line every second. The
 * Dlt hands every frame to the vECU console, which prints it as one line.
 */

#include "SwcReceiver.h"
#include "Rte_SwcReceiver.h"
#include "PRTE_DltArg.h"

/* "SWCR" / "CTRL": the DltSwcApplicationId and DltSwcContextId of the DltSwc
 * container that configures the Log and Trace service port of this component. */
#define SWCRECEIVER_DLT_APP_ID         (0x53574352u)
#define SWCRECEIVER_DLT_CONTEXT_ID     (0x4354524Cu)

/* Longest text argument of a log line. */
#define SWCRECEIVER_LOG_TEXT_MAX       (48u)

/* The state of SENDER's command input, as last reported. */
#define SWCRECEIVER_INPUT_VALID            (0u)
#define SWCRECEIVER_INPUT_COM_STOPPED      (1u)
#define SWCRECEIVER_INPUT_NO_FRAME         (2u)
#define SWCRECEIVER_INPUT_TIMEOUT          (3u)
#define SWCRECEIVER_INPUT_NOT_EVALUATED    (0xFFu)

/** One log line under construction: the verbose argument list of the message. */
typedef struct
{
    Dlt_MessagePayloadType Buffer;
    PRTE_DltArgBuilderType Args;
} SwcReceiver_LogType;

static uint16 SwcReceiver_Actual = 0u;
static uint16 SwcReceiver_Target = 0u;
static boolean SwcReceiver_AtTarget = TRUE;
static uint8 SwcReceiver_Alive = 0u;
static uint8 SwcReceiver_InputState = SWCRECEIVER_INPUT_NOT_EVALUATED;
static boolean SwcReceiver_FrameSeen = FALSE;
static uint8 SwcReceiver_LastAlive = 0u;
static uint8 SwcReceiver_StatusCycle = 0u;

#define SwcReceiver_START_SEC_CODE
#include "SwcReceiver_MemMap.h"

/** Appends one text argument (the text is copied into the uint8 form the
 *  argument builder takes; no libc in component code). */
static void SwcReceiver_LogText(SwcReceiver_LogType *log, const char *text)
{
    uint8 bytes[SWCRECEIVER_LOG_TEXT_MAX];
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < SWCRECEIVER_LOG_TEXT_MAX))
    {
        bytes[length] = (uint8)text[length];
        length++;
    }
    (void)PRTE_DltArg_AddString(&log->Args, bytes, length);
}

/** Starts a log line with its leading text. */
static void SwcReceiver_LogBegin(SwcReceiver_LogType *log, const char *text)
{
    PRTE_DltArg_Begin(&log->Args, log->Buffer, (uint16)sizeof(log->Buffer));
    SwcReceiver_LogText(log, text);
}

/** Appends a number as a signed 32-bit argument. */
static void SwcReceiver_LogNumber(SwcReceiver_LogType *log, sint32 value)
{
    (void)PRTE_DltArg_AddSint32(&log->Args, value);
}

/** Appends a named value: the name as a text argument, the value as a number. */
static void SwcReceiver_LogValue(SwcReceiver_LogType *log, const char *name, sint32 value)
{
    SwcReceiver_LogText(log, name);
    SwcReceiver_LogNumber(log, value);
}

/** Sends the line through the Log and Trace service port. */
static void SwcReceiver_LogSend(SwcReceiver_LogType *log, Dlt_MessageLogLevelType level)
{
    Dlt_MessageLogInfoType logInfo;

    logInfo.argCount = log->Args.ArgCount;
    logInfo.logLevel = level;
    logInfo.options = 0u;
    logInfo.contextId = SWCRECEIVER_DLT_CONTEXT_ID;
    logInfo.appId = SWCRECEIVER_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, log->Buffer, log->Args.Length);
}

/** The text that names a state of SENDER's command input. */
static const char *SwcReceiver_InputText(uint8 state)
{
    const char *text;

    switch (state)
    {
    case SWCRECEIVER_INPUT_VALID:
        text = "command of SENDER received";
        break;
    case SWCRECEIVER_INPUT_COM_STOPPED:
        text = "command invalid: communication stopped";
        break;
    case SWCRECEIVER_INPUT_NO_FRAME:
        text = "command invalid: no FrmSenderCommand yet";
        break;
    default:
        text = "command invalid: FrmSenderCommand timeout";
        break;
    }
    return text;
}

/** Judges SENDER's command input: the Rte status first, then whether a frame
 *  arrived. A frame is recognized by a change of the alive counter, or by the
 *  end of a timeout: the Rte clears the outdated state only when the signal is
 *  received again (SWS_Rte_08004). */
static uint8 SwcReceiver_JudgeInput(Std_ReturnType status, uint8 alive)
{
    uint8 state;

    if (Rte_IsInfrastructureError(status))
    {
        state = SWCRECEIVER_INPUT_COM_STOPPED;
    }
    else if (Rte_HasOverlayedError(status))
    {
        state = SWCRECEIVER_INPUT_TIMEOUT;
    }
    else
    {
        if ((alive != SwcReceiver_LastAlive) || (SwcReceiver_InputState == SWCRECEIVER_INPUT_TIMEOUT))
        {
            SwcReceiver_FrameSeen = TRUE;
        }
        state = (SwcReceiver_FrameSeen == FALSE) ? SWCRECEIVER_INPUT_NO_FRAME : SWCRECEIVER_INPUT_VALID;
    }
    SwcReceiver_LastAlive = alive;
    return state;
}

/** Moves the actual value one step toward the target (never past it). */
static void SwcReceiver_MoveTowardTarget(void)
{
    if (SwcReceiver_Actual < SwcReceiver_Target)
    {
        if ((uint16)(SwcReceiver_Target - SwcReceiver_Actual) > SWCRECEIVER_STEP)
        {
            SwcReceiver_Actual = (uint16)(SwcReceiver_Actual + SWCRECEIVER_STEP);
        }
        else
        {
            SwcReceiver_Actual = SwcReceiver_Target;
        }
    }
    else if (SwcReceiver_Actual > SwcReceiver_Target)
    {
        if ((uint16)(SwcReceiver_Actual - SwcReceiver_Target) > SWCRECEIVER_STEP)
        {
            SwcReceiver_Actual = (uint16)(SwcReceiver_Actual - SWCRECEIVER_STEP);
        }
        else
        {
            SwcReceiver_Actual = SwcReceiver_Target;
        }
    }
    else
    {
        /* At the target. */
    }
}

/** Entry point of RunnableEntity 'SwcReceiver_Init' (InitEvent, once from Rte_Start). */
FUNC(void, RTE_APPL_CODE) SwcReceiver_Init(void)
{
    SwcReceiver_LogType log;

    SwcReceiver_Actual = 0u;
    SwcReceiver_Target = 0u;
    SwcReceiver_AtTarget = TRUE;
    SwcReceiver_Alive = 0u;
    SwcReceiver_InputState = SWCRECEIVER_INPUT_NOT_EVALUATED;
    SwcReceiver_FrameSeen = FALSE;
    SwcReceiver_LastAlive = 0u;
    SwcReceiver_StatusCycle = 0u;

    SwcReceiver_LogBegin(&log, "SwcReceiver started");
    SwcReceiver_LogValue(&log, "actual", (sint32)SwcReceiver_Actual);
    SwcReceiver_LogValue(&log, "step", (sint32)SWCRECEIVER_STEP);
    SwcReceiver_LogSend(&log, DLT_LOG_INFO);
}

/** Entry point of RunnableEntity 'SwcReceiver_Step' (TimingEvent 100 ms). */
FUNC(void, RTE_APPL_CODE) SwcReceiver_Step(void)
{
    uint16 setpoint = 0u;
    uint8 alive = 0u;
    Std_ReturnType setpointStatus = Rte_Read_RpCommand_setpoint(&setpoint);
    Std_ReturnType aliveStatus = Rte_Read_RpCommand_alive(&alive);
    uint8 state;
    boolean valid;
    SwcReceiver_LogType log;

    /* SENDER's command: both signals ride one frame, a status of either one names the frame. */
    state = SwcReceiver_JudgeInput((setpointStatus != RTE_E_OK) ? setpointStatus : aliveStatus, alive);
    valid = (state == SWCRECEIVER_INPUT_VALID) ? TRUE : FALSE;
    if (state != SwcReceiver_InputState)
    {
        SwcReceiver_LogBegin(&log, SwcReceiver_InputText(state));
        if (valid != FALSE)
        {
            SwcReceiver_LogValue(&log, "setpoint", (sint32)setpoint);
        }
        else if (state == SWCRECEIVER_INPUT_TIMEOUT)
        {
            SwcReceiver_LogValue(&log, "holding actual", (sint32)SwcReceiver_Actual);
        }
        else
        {
            /* Nothing to add. */
        }
        SwcReceiver_LogSend(&log, (valid != FALSE) ? DLT_LOG_INFO : DLT_LOG_WARN);
        SwcReceiver_InputState = state;
    }

    /* Follow the setpoint while the command arrives; hold the actual value otherwise. */
    if (valid != FALSE)
    {
        if (setpoint != SwcReceiver_Target)
        {
            SwcReceiver_LogBegin(&log, "new setpoint");
            SwcReceiver_LogNumber(&log, (sint32)setpoint);
            SwcReceiver_LogValue(&log, "from actual", (sint32)SwcReceiver_Actual);
            SwcReceiver_LogSend(&log, DLT_LOG_INFO);
            SwcReceiver_Target = setpoint;
            SwcReceiver_AtTarget = FALSE;
        }
        SwcReceiver_MoveTowardTarget();
        if ((SwcReceiver_AtTarget == FALSE) && (SwcReceiver_Actual == SwcReceiver_Target))
        {
            SwcReceiver_AtTarget = TRUE;
            SwcReceiver_LogBegin(&log, "actual reached");
            SwcReceiver_LogNumber(&log, (sint32)SwcReceiver_Actual);
            SwcReceiver_LogSend(&log, DLT_LOG_INFO);
        }
    }

    /* The status: written every cycle, Com sends the I-PDU periodically. Before
     * the communication runs the write is refused (RTE_E_COM_STOPPED) and the
     * next cycle writes again. */
    SwcReceiver_Alive++;
    (void)Rte_Write_PpStatus_actual(SwcReceiver_Actual);
    (void)Rte_Write_PpStatus_alive(SwcReceiver_Alive);

    SwcReceiver_StatusCycle++;
    if (SwcReceiver_StatusCycle >= SWCRECEIVER_STATUS_CYCLES)
    {
        SwcReceiver_StatusCycle = 0u;
        SwcReceiver_LogBegin(&log, "status");
        SwcReceiver_LogValue(&log, "actual", (sint32)SwcReceiver_Actual);
        SwcReceiver_LogValue(&log, "setpoint", (sint32)SwcReceiver_Target);
        SwcReceiver_LogValue(&log, "valid", (valid != FALSE) ? 1 : 0);
        SwcReceiver_LogSend(&log, DLT_LOG_INFO);
    }
}

#define SwcReceiver_STOP_SEC_CODE
#include "SwcReceiver_MemMap.h"

/***********************************************************************************************************************
 *  END OF FILE: SwcReceiver.c
 **********************************************************************************************************************/
