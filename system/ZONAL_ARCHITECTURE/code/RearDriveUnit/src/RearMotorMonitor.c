/* RearMotorMonitor.c - Thermal model of the rear motor and its coolant; derives the torque limits. (RearDriveUnit, rear axle), ZONAL_ARCH example.
 *
 * RearMotorMonitor_Main (10 ms) heats and cools the motor with its power, derates its torque above the derating temperature and writes the limits and the thermal frame.
 * CAN frames (on SouthZone's CAN FD bus): writes RduThermal.
 * Links inside RearDriveUnit: gives RearMotorLimits, takes RearMotorState.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "RDRV", context "MMON").
 */
#include "RearMotorMonitor.h"
#include "Rte_RearMotorMonitor.h"
#include "PRTE_DltArg.h"

/* ---- the model ---------------------------------------------------------------------------------- */
/* edge.thermal: the motor and coolant temperatures (degrees Celsius) */
static float32 RearMotorMonitor_Temperature;
static boolean RearMotorMonitor_Derating;

#define RearMotorMonitor_START_SEC_CODE
#include "RearMotorMonitor_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** Appends a text argument (at most EDGE_LOG_TEXT_MAX characters). */
static void RearMotorMonitor_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < EDGE_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** edge.log: a state of the component and a value, one verbose INFO message. */
static void Edge_LogValue(const char *text, sint32 value)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;
    Dlt_MessageLogInfoType logInfo;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    RearMotorMonitor_AddText(&args, text);
    (void)PRTE_DltArg_AddSint32(&args, value);
    logInfo.argCount = args.ArgCount;
    logInfo.logLevel = DLT_LOG_INFO;
    logInfo.options = 0u;
    logInfo.contextId = EDGE_DLT_CONTEXT_ID;
    logInfo.appId = EDGE_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, buffer, args.Length);
}

/* ---- helpers --------------------------------------------------------------------------------------- */

/** A float32 rounded to the nearest sint16, held inside its range. */
static sint16 Edge_ToS16(float32 value)
{
    sint16 result;

    if (value <= -32768.0f)
    {
        result = -32768;
    }
    else if (value >= 32767.0f)
    {
        result = 32767;
    }
    else
    {
        result = (sint16)((value >= 0.0f) ? (value + 0.5f) : (value - 0.5f));
    }
    return result;
}

/** A float32 rounded to the nearest uint8, held inside its range. */
static uint8 Edge_ToU8(float32 value)
{
    uint8 result;

    if (value <= 0.0f)
    {
        result = 0u;
    }
    else if (value >= 255.0f)
    {
        result = 255u;
    }
    else
    {
        result = (uint8)(value + 0.5f);
    }
    return result;
}

/** The absolute value of a float32. */
static float32 Edge_Abs(float32 value)
{
    return (value < 0.0f) ? -value : value;
}

/** A float32 held inside [low, high]. */
static float32 Edge_Clamp(float32 value, float32 low, float32 high)
{
    float32 result = value;

    if (result < low)
    {
        result = low;
    }
    if (result > high)
    {
        result = high;
    }
    return result;
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** RearMotorMonitor_Init (InitEvent): the initial state of the component. */
FUNC(void, RTE_APPL_CODE) RearMotorMonitor_Init(void)
{
    RearMotorMonitor_Temperature = 30.0f;
    RearMotorMonitor_Derating = FALSE;
    Edge_LogValue("RearMotorMonitor started on RearDriveUnit", 0);
}

/** RearMotorMonitor_Main (TimingEvent 10 ms): heats and cools the motor with its power, derates its torque above the derating temperature and writes the limits and the thermal frame. */
FUNC(void, RTE_APPL_CODE) RearMotorMonitor_Main(void)
{
    float32 RearMotorState_Torque = 0.0f;
    float32 RearMotorState_Speed = 0.0f;

    (void)Rte_Read_RearMotorState_Torque(&RearMotorState_Torque);
    (void)Rte_Read_RearMotorState_Speed(&RearMotorState_Speed);

    float32 power = Edge_Abs(RearMotorState_Torque * RearMotorState_Speed * 0.000105f);
    float32 omega = Edge_Abs(RearMotorState_Speed) * 0.10472f;
    float32 factor = 1.0f;
    float32 maxTorque;
    float32 minTorque;
    float32 coolant;
    boolean derating;

    /* edge.thermal: heating 0.02 degC per kW and second, cooling 0.01 per second towards the start temperature */
    RearMotorMonitor_Temperature = RearMotorMonitor_Temperature + (((0.02f * power) - (0.01f * (RearMotorMonitor_Temperature - 30.0f))) * 0.01f);
    coolant = 30.0f + ((RearMotorMonitor_Temperature - 30.0f) * 0.4f);
    if (RearMotorMonitor_Temperature > 120.0f)
    {
        factor = Edge_Clamp(1.0f - ((RearMotorMonitor_Temperature - 120.0f) / 40.0f), 0.0f, 1.0f);
    }
    derating = (factor < 1.0f) ? TRUE : FALSE;
    if (derating != RearMotorMonitor_Derating)
    {
        RearMotorMonitor_Derating = derating;
        Edge_LogValue((derating != FALSE) ? "DERATING on, motor temperature (0.1 degC)" : "DERATING off, motor temperature (0.1 degC)", (sint32)(RearMotorMonitor_Temperature * 10.0f));
    }
    /* edge.thermal: the peak torques, derated, and the power limit at speed */
    maxTorque = 450.0f * factor;
    minTorque = -300.0f * factor;
    if (omega > 1.0f)
    {
        maxTorque = Edge_Clamp(maxTorque, 0.0f, 250000.0f / omega);
        minTorque = Edge_Clamp(minTorque, -250000.0f / omega, 0.0f);
    }

    (void)Rte_Write_RearMotorLimits_MaxTorque(maxTorque);
    (void)Rte_Write_RearMotorLimits_MinTorque(minTorque);
    (void)Rte_Write_RduThermal_MotorTemperature(Edge_ToU8((RearMotorMonitor_Temperature + 40.0f)));
    (void)Rte_Write_RduThermal_CoolantTemperature(Edge_ToU8((coolant + 40.0f)));
    (void)Rte_Write_RduThermal_MaxTorqueAvailable(Edge_ToS16((maxTorque / 0.0625f)));
    (void)Rte_Write_RduThermal_MinTorqueAvailable(Edge_ToS16((minTorque / 0.0625f)));
    (void)Rte_Write_RduThermal_Derating(derating);
}

#define RearMotorMonitor_STOP_SEC_CODE
#include "RearMotorMonitor_MemMap.h"
