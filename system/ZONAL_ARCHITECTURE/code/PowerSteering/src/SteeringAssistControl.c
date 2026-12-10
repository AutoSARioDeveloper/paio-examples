/* SteeringAssistControl.c - Speed-dependent steering assist and the overlay torque the Vehicle Computer requests. (PowerSteering, front axle, steering column), ZONAL_ARCH example.
 *
 * SteeringAssistControl_Main (10 ms) applies the overlay torque its zone requests (ramped), derives the driver torque and the assist from the vehicle speed and writes the status.
 * CAN frames (on WestZone's CAN FD bus): writes EpsStatus, reads EpsCommand, reads BrkWheelSpeed.
 * Links inside PowerSteering: gives SteeringOverlay.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "EPSC", context "ASST").
 */
#include "SteeringAssistControl.h"
#include "Rte_SteeringAssistControl.h"
#include "PRTE_DltArg.h"

/* ---- the model ---------------------------------------------------------------------------------- */
static float32 SteeringAssistControl_Overlay;
static boolean SteeringAssistControl_Active;

#define SteeringAssistControl_START_SEC_CODE
#include "SteeringAssistControl_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** Appends a text argument (at most EDGE_LOG_TEXT_MAX characters). */
static void SteeringAssistControl_AddText(PRTE_DltArgBuilderType *args, const char *text)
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
    SteeringAssistControl_AddText(&args, text);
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

/** A value moved towards its target by at most one step. */
static float32 Edge_Approach(float32 value, float32 target, float32 step)
{
    float32 result;

    if (value < (target - step))
    {
        result = value + step;
    }
    else if (value > (target + step))
    {
        result = value - step;
    }
    else
    {
        result = target;
    }
    return result;
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** SteeringAssistControl_Init (InitEvent): the initial state of the component. */
FUNC(void, RTE_APPL_CODE) SteeringAssistControl_Init(void)
{
    SteeringAssistControl_Overlay = 0.0f;
    SteeringAssistControl_Active = FALSE;
    Edge_LogValue("SteeringAssistControl started on PowerSteering", 0);
}

/** SteeringAssistControl_Main (TimingEvent 10 ms): applies the overlay torque its zone requests (ramped), derives the driver torque and the assist from the vehicle speed and writes the status. */
FUNC(void, RTE_APPL_CODE) SteeringAssistControl_Main(void)
{
    sint16 EpsCommand_OverlayTorqueRequest = 0;
    boolean EpsCommand_OverlayEnable = FALSE;
    uint16 BrkWheelSpeed_VehicleSpeed = 0;
    uint16 BrkWheelSpeed_WheelSpeedFrontLeft = 0;
    uint16 BrkWheelSpeed_WheelSpeedFrontRight = 0;
    uint16 BrkWheelSpeed_WheelSpeedRearLeft = 0;
    uint16 BrkWheelSpeed_WheelSpeedRearRight = 0;

    (void)Rte_Read_EpsCommand_OverlayTorqueRequest(&EpsCommand_OverlayTorqueRequest);
    (void)Rte_Read_EpsCommand_OverlayEnable(&EpsCommand_OverlayEnable);
    (void)Rte_Read_BrkWheelSpeed_VehicleSpeed(&BrkWheelSpeed_VehicleSpeed);
    (void)Rte_Read_BrkWheelSpeed_WheelSpeedFrontLeft(&BrkWheelSpeed_WheelSpeedFrontLeft);
    (void)Rte_Read_BrkWheelSpeed_WheelSpeedFrontRight(&BrkWheelSpeed_WheelSpeedFrontRight);
    (void)Rte_Read_BrkWheelSpeed_WheelSpeedRearLeft(&BrkWheelSpeed_WheelSpeedRearLeft);
    (void)Rte_Read_BrkWheelSpeed_WheelSpeedRearRight(&BrkWheelSpeed_WheelSpeedRearRight);

    float32 target = (EpsCommand_OverlayEnable != FALSE) ? ((float32)EpsCommand_OverlayTorqueRequest * 0.01f) : 0.0f;
    float32 speed = ((float32)BrkWheelSpeed_VehicleSpeed * 0.01f);
    float32 gain;
    float32 driver;
    boolean active;

    /* edge.steering: the overlay torque ramps at 5 Nm per second */
    SteeringAssistControl_Overlay = Edge_Approach(SteeringAssistControl_Overlay, target, 0.05f);
    active = (SteeringAssistControl_Overlay != 0.0f) ? TRUE : FALSE;
    if (active != SteeringAssistControl_Active)
    {
        SteeringAssistControl_Active = active;
        Edge_LogValue((active != FALSE) ? "OVERLAY active, request (0.01 Nm)" : "OVERLAY ended, request (0.01 Nm)", (sint32)(target * 100.0f));
    }
    /* edge.steering: the driver holds 30 % of the overlay; the assist gain falls from 3 at standstill to 1 at 100 km/h */
    driver = -0.3f * SteeringAssistControl_Overlay;
    gain = 3.0f - ((2.0f * Edge_Clamp(speed, 0.0f, 100.0f)) / 100.0f);

    (void)Rte_Write_SteeringOverlay_OverlayTorque(SteeringAssistControl_Overlay);
    (void)Rte_Write_EpsStatus_DriverTorque(Edge_ToS16((driver / 0.01f)));
    (void)Rte_Write_EpsStatus_AssistTorque(Edge_ToS16((driver * gain / 0.01f)));
    (void)Rte_Write_EpsStatus_OverlayTorque(Edge_ToS16((SteeringAssistControl_Overlay / 0.01f)));
    (void)Rte_Write_EpsStatus_OverlayActive(active);
}

#define SteeringAssistControl_STOP_SEC_CODE
#include "SteeringAssistControl_MemMap.h"
