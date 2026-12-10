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
 * \file Sensor.c
 * \brief Application software component 'Sensor' — the input stage.
 *
 * Sensor_Step (TimingEvent 100 ms) reads the two received frames through the
 * generated Rte API (SWS_Rte_01003, no direct BSW call):
 *  - RpSensorRaw: SensorRaw (sint16, 0.01 per bit) and SensorAlive (uint8) of
 *    FrmSensorValue 0x100. The port carries an aliveTimeout of 0.5 s, so the
 *    Rte reports a value older than that with the overlay error
 *    RTE_E_MAX_AGE_EXCEEDED (SWS_Rte_02703).
 *  - RpCalibration: CalibGain (uint16, 0.001 per bit) and CalibOffset (sint16,
 *    0.01 per bit) of FrmSensorCalibration 0x101; until the first frame the
 *    Rte returns the init values (gain 1000 = 1.0, offset 0).
 * It writes the calibrated value value = raw x gain / 1000 + offset and its
 * validity through PpSensorData. The value is valid while the frame arrives
 * in time and its alive counter moves.
 *
 * Logging goes through the Log and Trace service port RpDltLog
 * (SWS_Dlt_00644): one line when the validity or the calibration changes,
 * and one status line every second. The Dlt hands every frame to the vECU
 * console, which prints it as one line.
 */

#include "Sensor.h"
#include "Rte_Sensor.h"
#include "PRTE_DltArg.h"

/* "SENS" / "DATA": the DltSwcApplicationId and DltSwcContextId of the DltSwc
 * container that configures the Log and Trace service port of this component. */
#define SENSOR_DLT_APP_ID       (0x53454E53u)
#define SENSOR_DLT_CONTEXT_ID   (0x44415441u)

/* Longest text argument of a log line. */
#define SENSOR_LOG_TEXT_MAX     (48u)

/* The state of the sensor input, as last reported. */
#define SENSOR_INPUT_VALID          (0u)
#define SENSOR_INPUT_COM_STOPPED    (1u)
#define SENSOR_INPUT_NO_FRAME       (2u)
#define SENSOR_INPUT_TIMEOUT        (3u)
#define SENSOR_INPUT_FROZEN         (4u)
#define SENSOR_INPUT_NOT_EVALUATED  (0xFFu)

/** One log line under construction: the verbose argument list of the message. */
typedef struct
{
    Dlt_MessagePayloadType Buffer;
    PRTE_DltArgBuilderType Args;
} Sensor_LogType;

static uint8 Sensor_InputState = SENSOR_INPUT_NOT_EVALUATED;
static boolean Sensor_FrameSeen = FALSE;
static uint8 Sensor_LastAlive = 0u;
static uint8 Sensor_SameAliveCycles = 0u;
static uint16 Sensor_Gain = (uint16)SENSOR_GAIN_UNITY;
static sint16 Sensor_Offset = 0;
static sint16 Sensor_LastRaw = 0;
static sint16 Sensor_Value = 0;
static uint8 Sensor_StatusCycle = 0u;

#define Sensor_START_SEC_CODE
#include "Sensor_MemMap.h"

/** Appends one text argument (the text is copied into the uint8 form the
 *  argument builder takes; no libc in component code). */
static void Sensor_LogText(Sensor_LogType *log, const char *text)
{
    uint8 bytes[SENSOR_LOG_TEXT_MAX];
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < SENSOR_LOG_TEXT_MAX))
    {
        bytes[length] = (uint8)text[length];
        length++;
    }
    (void)PRTE_DltArg_AddString(&log->Args, bytes, length);
}

/** Starts a log line with its leading text. */
static void Sensor_LogBegin(Sensor_LogType *log, const char *text)
{
    PRTE_DltArg_Begin(&log->Args, log->Buffer, (uint16)sizeof(log->Buffer));
    Sensor_LogText(log, text);
}

/** Appends a named value: the name as a text argument, the value as a signed
 *  32-bit argument. */
static void Sensor_LogValue(Sensor_LogType *log, const char *name, sint32 value)
{
    Sensor_LogText(log, name);
    (void)PRTE_DltArg_AddSint32(&log->Args, value);
}

/** Sends the line through the Log and Trace service port. */
static void Sensor_LogSend(Sensor_LogType *log, Dlt_MessageLogLevelType level)
{
    Dlt_MessageLogInfoType logInfo;

    logInfo.argCount = log->Args.ArgCount;
    logInfo.logLevel = level;
    logInfo.options = 0u;
    logInfo.contextId = SENSOR_DLT_CONTEXT_ID;
    logInfo.appId = SENSOR_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, log->Buffer, log->Args.Length);
}

/** The text that names an input state. */
static const char *Sensor_InputText(uint8 state)
{
    const char *text;

    switch (state)
    {
    case SENSOR_INPUT_VALID:
        text = "input valid";
        break;
    case SENSOR_INPUT_COM_STOPPED:
        text = "input invalid: communication stopped";
        break;
    case SENSOR_INPUT_NO_FRAME:
        text = "input invalid: no FrmSensorValue received yet";
        break;
    case SENSOR_INPUT_TIMEOUT:
        text = "input invalid: FrmSensorValue timeout";
        break;
    default:
        text = "input invalid: alive counter frozen";
        break;
    }
    return text;
}

/** Judges the raw input: the Rte status first, then whether the alive counter
 *  moves. A frame is recognized by a change of the counter, or by the end of a
 *  timeout: the Rte clears the outdated state only when the signal is received
 *  again (SWS_Rte_08004). */
static uint8 Sensor_JudgeInput(Std_ReturnType rawStatus, uint8 alive)
{
    uint8 state;

    if (Rte_IsInfrastructureError(rawStatus))
    {
        state = SENSOR_INPUT_COM_STOPPED;
    }
    else if (Rte_HasOverlayedError(rawStatus))
    {
        state = SENSOR_INPUT_TIMEOUT;
    }
    else
    {
        if ((alive != Sensor_LastAlive) || (Sensor_InputState == SENSOR_INPUT_TIMEOUT))
        {
            Sensor_FrameSeen = TRUE;
            Sensor_SameAliveCycles = 0u;
        }
        else if (Sensor_SameAliveCycles < SENSOR_ALIVE_FROZEN_CYCLES)
        {
            Sensor_SameAliveCycles++;
        }
        else
        {
            /* The counter keeps its value: the count stays at the limit. */
        }

        if (Sensor_FrameSeen == FALSE)
        {
            state = SENSOR_INPUT_NO_FRAME;
        }
        else if (Sensor_SameAliveCycles >= SENSOR_ALIVE_FROZEN_CYCLES)
        {
            state = SENSOR_INPUT_FROZEN;
        }
        else
        {
            state = SENSOR_INPUT_VALID;
        }
    }
    Sensor_LastAlive = alive;
    return state;
}

/** Takes the received calibration when the read succeeded and the gain is not 0;
 *  a change is logged. */
static void Sensor_UpdateCalibration(void)
{
    uint16 gain = (uint16)SENSOR_GAIN_UNITY;
    sint16 offset = 0;
    Std_ReturnType gainStatus = Rte_Read_RpCalibration_gain(&gain);
    Std_ReturnType offsetStatus = Rte_Read_RpCalibration_offset(&offset);
    Sensor_LogType log;

    if ((gainStatus == RTE_E_OK) && (offsetStatus == RTE_E_OK) && (gain != 0u))
    {
        if ((gain != Sensor_Gain) || (offset != Sensor_Offset))
        {
            Sensor_Gain = gain;
            Sensor_Offset = offset;
            Sensor_LogBegin(&log, "calibration changed");
            Sensor_LogValue(&log, "gain", (sint32)gain);
            Sensor_LogValue(&log, "offset", (sint32)offset);
            Sensor_LogSend(&log, DLT_LOG_INFO);
        }
    }
}

/** value = raw x gain / 1000 + offset, limited to the sint16 range. */
static sint16 Sensor_Calibrate(sint16 raw)
{
    sint32 value = (((sint32)raw * (sint32)Sensor_Gain) / SENSOR_GAIN_UNITY) + (sint32)Sensor_Offset;

    if (value > 32767)
    {
        value = 32767;
    }
    else if (value < -32768)
    {
        value = -32768;
    }
    else
    {
        /* Within the range. */
    }
    return (sint16)value;
}

/** Entry point of RunnableEntity 'Sensor_Init' (InitEvent, once from Rte_Start). */
FUNC(void, RTE_APPL_CODE) Sensor_Init(void)
{
    Sensor_LogType log;

    Sensor_InputState = SENSOR_INPUT_NOT_EVALUATED;
    Sensor_FrameSeen = FALSE;
    Sensor_LastAlive = 0u;
    Sensor_SameAliveCycles = 0u;
    Sensor_Gain = (uint16)SENSOR_GAIN_UNITY;
    Sensor_Offset = 0;
    Sensor_LastRaw = 0;
    Sensor_Value = 0;
    Sensor_StatusCycle = 0u;

    Sensor_LogBegin(&log, "Sensor started");
    Sensor_LogValue(&log, "gain", (sint32)Sensor_Gain);
    Sensor_LogValue(&log, "offset", (sint32)Sensor_Offset);
    Sensor_LogSend(&log, DLT_LOG_INFO);
}

/** Entry point of RunnableEntity 'Sensor_Step' (TimingEvent 100 ms). */
FUNC(void, RTE_APPL_CODE) Sensor_Step(void)
{
    sint16 raw = 0;
    uint8 alive = 0u;
    Std_ReturnType rawStatus = Rte_Read_RpSensorRaw_raw(&raw);
    Std_ReturnType aliveStatus = Rte_Read_RpSensorRaw_alive(&alive);
    uint8 state;
    boolean valid;
    Sensor_LogType log;

    /* Both signals ride one frame: a status of either one names the frame. */
    state = Sensor_JudgeInput((rawStatus != RTE_E_OK) ? rawStatus : aliveStatus, alive);
    valid = (state == SENSOR_INPUT_VALID) ? TRUE : FALSE;

    Sensor_UpdateCalibration();
    if (valid != FALSE)
    {
        Sensor_LastRaw = raw;
        Sensor_Value = Sensor_Calibrate(raw);
    }

    /* The last valid value stays with the validity flag cleared. */
    (void)Rte_Write_PpSensorData_value(Sensor_Value);
    (void)Rte_Write_PpSensorData_valid(valid);

    if (state != Sensor_InputState)
    {
        Sensor_LogBegin(&log, Sensor_InputText(state));
        if (valid != FALSE)
        {
            Sensor_LogValue(&log, "raw", (sint32)raw);
            Sensor_LogValue(&log, "alive", (sint32)alive);
        }
        Sensor_LogSend(&log, (valid != FALSE) ? DLT_LOG_INFO : DLT_LOG_WARN);
        Sensor_InputState = state;
    }

    Sensor_StatusCycle++;
    if (Sensor_StatusCycle >= SENSOR_STATUS_CYCLES)
    {
        Sensor_StatusCycle = 0u;
        Sensor_LogBegin(&log, "status");
        Sensor_LogValue(&log, "raw", (sint32)Sensor_LastRaw);
        Sensor_LogValue(&log, "value", (sint32)Sensor_Value);
        Sensor_LogValue(&log, "valid", (valid != FALSE) ? 1 : 0);
        Sensor_LogSend(&log, DLT_LOG_INFO);
    }
}

#define Sensor_STOP_SEC_CODE
#include "Sensor_MemMap.h"

/***********************************************************************************************************************
 *  END OF FILE: Sensor.c
 **********************************************************************************************************************/
