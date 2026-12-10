/* SteeringAngleSensing.c - Steering wheel angle and angle speed (the driver keeps the wheel straight; an overlay torque turns it). (PowerSteering, front axle, steering column), ZONAL_ARCH example.
 *
 * SteeringAngleSensing_Main (10 ms) moves the steering wheel with the overlay torque (the driver brings it back when there is none) and writes the angle and its speed.
 * CAN frames (on WestZone's CAN FD bus): writes EpsAngle, reads WzVehicleState.
 * Links inside PowerSteering: takes SteeringOverlay.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "EPSC", context "ANGL").
 */
#include "SteeringAngleSensing.h"
#include "Rte_SteeringAngleSensing.h"
#include "PRTE_DltArg.h"

/* ---- the model ---------------------------------------------------------------------------------- */
static float32 SteeringAngleSensing_Angle;

#define SteeringAngleSensing_START_SEC_CODE
#include "SteeringAngleSensing_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** Appends a text argument (at most EDGE_LOG_TEXT_MAX characters). */
static void SteeringAngleSensing_AddText(PRTE_DltArgBuilderType *args, const char *text)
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
    SteeringAngleSensing_AddText(&args, text);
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

/** SteeringAngleSensing_Init (InitEvent): the initial state of the component. */
FUNC(void, RTE_APPL_CODE) SteeringAngleSensing_Init(void)
{
    SteeringAngleSensing_Angle = 0.0f;
    Edge_LogValue("SteeringAngleSensing started on PowerSteering", 0);
}

/** SteeringAngleSensing_Main (TimingEvent 10 ms): moves the steering wheel with the overlay torque (the driver brings it back when there is none) and writes the angle and its speed. */
FUNC(void, RTE_APPL_CODE) SteeringAngleSensing_Main(void)
{
    uint32 WzVehicleState_ScenarioTimeMs = 0;
    uint8 WzVehicleState_PowerOptimizeLevel = 0;
    float32 SteeringOverlay_OverlayTorque = 0.0f;

    (void)Rte_Read_WzVehicleState_ScenarioTimeMs(&WzVehicleState_ScenarioTimeMs);
    (void)Rte_Read_WzVehicleState_PowerOptimizeLevel(&WzVehicleState_PowerOptimizeLevel);
    (void)Rte_Read_SteeringOverlay_OverlayTorque(&SteeringOverlay_OverlayTorque);

    float32 torque = SteeringOverlay_OverlayTorque;
    float32 speed;

    /* edge.steering: 1 degree per second per Nm of overlay torque; without it the driver returns the wheel at 3 degrees per second */
    if (torque != 0.0f)
    {
        speed = torque * 1.0f;
    }
    else if (SteeringAngleSensing_Angle > 0.0f)
    {
        speed = -Edge_Clamp(SteeringAngleSensing_Angle / 0.01f, 0.0f, 3.0f);
    }
    else
    {
        speed = Edge_Clamp(-SteeringAngleSensing_Angle / 0.01f, 0.0f, 3.0f);
    }
    SteeringAngleSensing_Angle = SteeringAngleSensing_Angle + (speed * 0.01f);

    (void)Rte_Write_EpsAngle_SteeringWheelAngle(Edge_ToS16((SteeringAngleSensing_Angle / 0.1f)));
    (void)Rte_Write_EpsAngle_SteeringAngleSpeed(Edge_ToS16((speed / 0.0625f)));
}

#define SteeringAngleSensing_STOP_SEC_CODE
#include "SteeringAngleSensing_MemMap.h"
