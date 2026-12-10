/* StateEstimator.c - Current sensor, state of charge and state of health, battery voltage and the charge and discharge power limits. (BatteryManagement, traction battery under the floor), ZONAL_ARCH example.
 *
 * StateEstimator_Main (10 ms) estimates the state of charge from the battery current (the road's power while driving, the charging current while charging) and writes the pack state and its limits.
 * CAN frames (on EastZone's CAN FD bus): writes BmsPack, reads EzVehicleState, reads ChgSession.
 * Links inside BatteryManagement: gives PackState, takes HvState.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "BMSC", context "SOCE").
 */
#include "StateEstimator.h"
#include "Rte_StateEstimator.h"
#include "PRTE_DltArg.h"

/* ---- the model ---------------------------------------------------------------------------------- */
/* edge.soc: the state of charge (percent) and the battery current into the battery (A) */
static float32 StateEstimator_Soc;
static float32 StateEstimator_Current;
static sint32 StateEstimator_LoggedSoc;

#define StateEstimator_START_SEC_CODE
#include "StateEstimator_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** Appends a text argument (at most EDGE_LOG_TEXT_MAX characters). */
static void StateEstimator_AddText(PRTE_DltArgBuilderType *args, const char *text)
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
    StateEstimator_AddText(&args, text);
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

/** A float32 rounded to the nearest uint16, held inside its range. */
static uint16 Edge_ToU16(float32 value)
{
    uint16 result;

    if (value <= 0.0f)
    {
        result = 0u;
    }
    else if (value >= 65535.0f)
    {
        result = 65535u;
    }
    else
    {
        result = (uint16)(value + 0.5f);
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

/** edge.scenario: the scenario time in seconds of the zone's clock (it repeats every 120 s). */
static float32 Edge_Seconds(uint32 ms)
{
    return (float32)(ms % 120000u) / 1000.0f;
}

/** edge.road: the vehicle speed of the scripted road at a scenario time (km/h). */
static float32 Edge_RoadSpeedKmh(float32 t)
{
    float32 speed;

    if (t < 17.0f)
    {
        speed = 0.0f;
    }
    else if (t < 30.0f)
    {
        speed = (60.0f * (t - 17.0f)) / 13.0f;
    }
    else if (t < 45.0f)
    {
        speed = 60.0f;
    }
    else if (t < 55.0f)
    {
        speed = (60.0f * (55.0f - t)) / 10.0f;
    }
    else
    {
        speed = 0.0f;
    }
    return speed;
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** StateEstimator_Init (InitEvent): the initial state of the component. */
FUNC(void, RTE_APPL_CODE) StateEstimator_Init(void)
{
    StateEstimator_Soc = 79.5f;
    StateEstimator_Current = 0.0f;
    StateEstimator_LoggedSoc = (sint32)StateEstimator_Soc;
    Edge_LogValue("StateEstimator started on BatteryManagement", 0);
}

/** StateEstimator_Main (TimingEvent 10 ms): estimates the state of charge from the battery current (the road's power while driving, the charging current while charging) and writes the pack state and its limits. */
FUNC(void, RTE_APPL_CODE) StateEstimator_Main(void)
{
    uint32 EzVehicleState_ScenarioTimeMs = 0;
    uint8 EzVehicleState_PowerOptimizeLevel = 0;
    uint8 ChgSession_Indicator = 0;
    boolean ChgSession_Charging = FALSE;
    uint16 ChgSession_ChargeCurrent = 0;
    uint16 ChgSession_ChargeVoltage = 0;
    uint16 ChgSession_StationMaxCurrent = 0;
    uint16 ChgSession_TimeToComplete = 0;
    uint8 ChgSession_ChargeLimit = 0;
    boolean HvState_Connected = FALSE;

    (void)Rte_Read_EzVehicleState_ScenarioTimeMs(&EzVehicleState_ScenarioTimeMs);
    (void)Rte_Read_EzVehicleState_PowerOptimizeLevel(&EzVehicleState_PowerOptimizeLevel);
    (void)Rte_Read_ChgSession_Indicator(&ChgSession_Indicator);
    (void)Rte_Read_ChgSession_Charging(&ChgSession_Charging);
    (void)Rte_Read_ChgSession_ChargeCurrent(&ChgSession_ChargeCurrent);
    (void)Rte_Read_ChgSession_ChargeVoltage(&ChgSession_ChargeVoltage);
    (void)Rte_Read_ChgSession_StationMaxCurrent(&ChgSession_StationMaxCurrent);
    (void)Rte_Read_ChgSession_TimeToComplete(&ChgSession_TimeToComplete);
    (void)Rte_Read_ChgSession_ChargeLimit(&ChgSession_ChargeLimit);
    (void)Rte_Read_HvState_Connected(&HvState_Connected);

    float32 t = Edge_Seconds(EzVehicleState_ScenarioTimeMs);
    float32 v = Edge_RoadSpeedKmh(t) / 3.6f;
    float32 a = (v - (Edge_RoadSpeedKmh(t - 0.01f) / 3.6f)) / 0.01f;
    float32 force = 0.0f;
    float32 power;
    float32 voltage;
    float32 maxCurrent;
    float32 maxCharge;

    /* edge.soc: the road's power at the wheels (mass 2100 kg, rolling 200 N, drag 0.3 N per (m/s)^2), through the drivetrain (0.9) */
    if (v > 0.0f)
    {
        force = (2100.0f * a) + 200.0f + (0.3f * v * v);
    }
    power = force * v;
    power = (power > 0.0f) ? (power / 0.9f) : (power * 0.9f);
    if (HvState_Connected == FALSE)
    {
        StateEstimator_Current = 0.0f;
    }
    else if (ChgSession_Charging != FALSE)
    {
        StateEstimator_Current = ((float32)ChgSession_ChargeCurrent * 0.1f);
    }
    else
    {
        StateEstimator_Current = -power / (96.0f * (3.3f + (0.009f * StateEstimator_Soc)));
    }
    StateEstimator_Soc = Edge_Clamp(StateEstimator_Soc + ((StateEstimator_Current * 0.01f * 100.0f) / (3600.0f * 231.0f)), 0.0f, 100.0f);
    voltage = (96.0f * (3.3f + (0.009f * StateEstimator_Soc))) + (StateEstimator_Current * 0.06f);
    if ((sint32)StateEstimator_Soc != StateEstimator_LoggedSoc)
    {
        StateEstimator_LoggedSoc = (sint32)StateEstimator_Soc;
        Edge_LogValue("SOC (0.01 %)", (sint32)(StateEstimator_Soc * 100.0f));
    }
    /* edge.soc: the charging current keeps the battery below 403 V; the charge power tapers above 80 % */
    maxCurrent = Edge_Clamp((403.0f - (96.0f * (3.3f + (0.009f * StateEstimator_Soc)))) / 0.06f, 0.0f, 625.0f);
    maxCharge = 250.0f * Edge_Clamp((100.0f - StateEstimator_Soc) / 20.0f, 0.05f, 1.0f);

    (void)Rte_Write_PackState_StateOfCharge(StateEstimator_Soc);
    (void)Rte_Write_PackState_Current(StateEstimator_Current);
    (void)Rte_Write_PackState_Voltage(voltage);
    (void)Rte_Write_BmsPack_StateOfCharge(Edge_ToU16((StateEstimator_Soc / 0.01f)));
    (void)Rte_Write_BmsPack_StateOfChargeDisplayed(Edge_ToU16((Edge_Clamp(((StateEstimator_Soc - 3.0f) * 100.0f) / 94.0f, 0.0f, 100.0f) / 0.01f)));
    (void)Rte_Write_BmsPack_StateOfHealth(Edge_ToU8((96.5f / 0.5f)));
    (void)Rte_Write_BmsPack_PackVoltage(Edge_ToU16((voltage / 0.1f)));
    (void)Rte_Write_BmsPack_PackCurrent(Edge_ToS16((StateEstimator_Current / 0.1f)));
    (void)Rte_Write_BmsPack_MaxChargePower(Edge_ToU16((maxCharge / 0.1f)));
    (void)Rte_Write_BmsPack_MaxDischargePower(Edge_ToU16((300.0f / 0.1f)));
    (void)Rte_Write_BmsPack_MaxChargeCurrent(Edge_ToU16((maxCurrent / 0.1f)));
    (void)Rte_Write_BmsPack_MaxChargeVoltage(Edge_ToU16((403.0f / 0.1f)));
    (void)Rte_Write_BmsPack_ChargeAllowed(((HvState_Connected != FALSE) && (StateEstimator_Soc < 100.0f)) ? TRUE : FALSE);
}

#define StateEstimator_STOP_SEC_CODE
#include "StateEstimator_MemMap.h"
