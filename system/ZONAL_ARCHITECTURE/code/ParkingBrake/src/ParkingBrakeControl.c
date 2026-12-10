/* ParkingBrakeControl.c - The two rear caliper actuators: apply, release and the actuator state. (ParkingBrake, rear axle, brake calipers), ZONAL_ARCH example.
 *
 * ParkingBrakeControl_Main (10 ms) clamps and releases the rear calipers on the switch requests of its zone and writes the actuator state.
 * CAN frames (on SouthZone's CAN FD bus): writes EpbStatus, reads EpbCommand.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "EPBC", context "EPBC").
 */
#include "ParkingBrakeControl.h"
#include "Rte_ParkingBrakeControl.h"
#include "PRTE_DltArg.h"

/* ---- the model ---------------------------------------------------------------------------------- */
static uint8 ParkingBrakeControl_State;
static float32 ParkingBrakeControl_TimeS;

#define ParkingBrakeControl_START_SEC_CODE
#include "ParkingBrakeControl_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** Appends a text argument (at most EDGE_LOG_TEXT_MAX characters). */
static void ParkingBrakeControl_AddText(PRTE_DltArgBuilderType *args, const char *text)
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
    ParkingBrakeControl_AddText(&args, text);
    (void)PRTE_DltArg_AddSint32(&args, value);
    logInfo.argCount = args.ArgCount;
    logInfo.logLevel = DLT_LOG_INFO;
    logInfo.options = 0u;
    logInfo.contextId = EDGE_DLT_CONTEXT_ID;
    logInfo.appId = EDGE_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, buffer, args.Length);
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** ParkingBrakeControl_Init (InitEvent): the initial state of the component. */
FUNC(void, RTE_APPL_CODE) ParkingBrakeControl_Init(void)
{
    /* the vehicle is parked at power up */
    ParkingBrakeControl_State = 1u /* CLOSED */;
    ParkingBrakeControl_TimeS = 0.0f;
    Edge_LogValue("ParkingBrakeControl started on ParkingBrake", 0);
}

/** ParkingBrakeControl_Main (TimingEvent 10 ms): clamps and releases the rear calipers on the switch requests of its zone and writes the actuator state. */
FUNC(void, RTE_APPL_CODE) ParkingBrakeControl_Main(void)
{
    uint8 EpbCommand_SwitchRequest = 0;
    boolean EpbCommand_AutoApplyEnable = FALSE;

    (void)Rte_Read_EpbCommand_SwitchRequest(&EpbCommand_SwitchRequest);
    (void)Rte_Read_EpbCommand_AutoApplyEnable(&EpbCommand_AutoApplyEnable);

    uint8 request = EpbCommand_SwitchRequest;
    uint8 next = ParkingBrakeControl_State;

    ParkingBrakeControl_TimeS = ParkingBrakeControl_TimeS + 0.01f;
    /* edge.epb: the calipers clamp or release in 1 s (request 1 RELEASE, 2 APPLY) */
    if ((request == 2u) && ((ParkingBrakeControl_State == 3u /* RELEASED */) || (ParkingBrakeControl_State == 4u /* RELEASING */)))
    {
        next = 2u /* CLOSING */;
    }
    else if ((request == 1u) && ((ParkingBrakeControl_State == 1u /* CLOSED */) || (ParkingBrakeControl_State == 2u /* CLOSING */)))
    {
        next = 4u /* RELEASING */;
    }
    else if ((ParkingBrakeControl_State == 2u /* CLOSING */) && (ParkingBrakeControl_TimeS >= 1.0f))
    {
        next = 1u /* CLOSED */;
    }
    else if ((ParkingBrakeControl_State == 4u /* RELEASING */) && (ParkingBrakeControl_TimeS >= 1.0f))
    {
        next = 3u /* RELEASED */;
    }
    else
    {
    }
    if (next != ParkingBrakeControl_State)
    {
        ParkingBrakeControl_State = next;
        ParkingBrakeControl_TimeS = 0.0f;
        Edge_LogValue("EPB state (TT_ParkingBrakeState)", (sint32)next);
    }

    (void)Rte_Write_EpbStatus_ActuatorState(ParkingBrakeControl_State);
    (void)Rte_Write_EpbStatus_Engaged(((ParkingBrakeControl_State == 1u /* CLOSED */) || (ParkingBrakeControl_State == 4u /* RELEASING */)) ? TRUE : FALSE);
    (void)Rte_Write_EpbStatus_AutoApplyEnabled(EpbCommand_AutoApplyEnable);
}

#define ParkingBrakeControl_STOP_SEC_CODE
#include "ParkingBrakeControl_MemMap.h"
