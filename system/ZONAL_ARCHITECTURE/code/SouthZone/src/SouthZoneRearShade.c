/* SouthZoneRearShade.c - CabinRearShade of the SouthZone (rear of the vehicle), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 3) of the service CabinRearShade,
 * which the RTE carries over SOME/IP to the Vehicle Computer: rear window shade.
 * its status goes out through the port CabinRearShadeStatus (sender-receiver); each operation of its port CabinRearShadeCommand (client-server) is served by its own runnable.
 * SouthZoneRearShade_Main (10 ms) simulates its actuators, writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "SBCM", context "RSHD").
 *
 * Software requirements: zone.status, zone.commands, zone.simulation, zone.log.
 */
#include "SouthZoneRearShade.h"
#include "Rte_SouthZoneRearShade.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static MovableItemStatus SouthZoneRearShade_CabinRearShade;
static Bcm_TxType SouthZoneRearShade_CabinRearShadeTx;
static Bcm_ItemType SouthZoneRearShade_RearShade;

#define SouthZoneRearShade_START_SEC_CODE
#include "SouthZoneRearShade_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *SouthZoneRearShade_ResultText(CommandResultType result)
{
    const char *text;

    if (result == CommandResult_ACCEPTED)
    {
        text = "ACCEPTED";
    }
    else if (result == CommandResult_REJECTED)
    {
        text = "REJECTED";
    }
    else if (result == CommandResult_NOT_SUPPORTED)
    {
        text = "NOT_SUPPORTED";
    }
    else
    {
        text = "OUT_OF_RANGE";
    }
    return text;
}

/** Appends a text argument (at most BCM_LOG_TEXT_MAX characters). */
static void SouthZoneRearShade_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void SouthZoneRearShade_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
{
    Dlt_MessageLogInfoType logInfo;

    logInfo.argCount = args->ArgCount;
    logInfo.logLevel = DLT_LOG_INFO;
    logInfo.options = 0u;
    logInfo.contextId = BCM_DLT_CONTEXT_ID;
    logInfo.appId = BCM_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, buffer, args->Length);
}

/** zone.log: a state of the component. */
static void SouthZoneRearShade_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    SouthZoneRearShade_AddText(&args, text);
    SouthZoneRearShade_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void SouthZoneRearShade_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    SouthZoneRearShade_AddText(&args, "CMD");
    SouthZoneRearShade_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    SouthZoneRearShade_AddText(&args, SouthZoneRearShade_ResultText(result));
    SouthZoneRearShade_Send(&args, buffer);
}

/* ---- helpers --------------------------------------------------------------------------------------- */

/** Sets an 8-bit status member (an uint8 or an enumeration) and marks its status changed. */
static void Bcm_Set8(uint8 *member, uint8 value, boolean *changed)
{
    if (*member != value)
    {
        *member = value;
        *changed = TRUE;
    }
}

/** Sets a boolean status member and marks its status changed. */
static void Bcm_SetBool(boolean *member, boolean value, boolean *changed)
{
    if (*member != value)
    {
        *member = value;
        *changed = TRUE;
    }
}

/** zone.status: whether a status is due (changed, or BCM_STATUS_CYCLE_MS since its last write). */
static boolean Bcm_TxDue(Bcm_TxType *tx)
{
    boolean due;

    tx->SinceMs = (uint16)(tx->SinceMs + BCM_TICK_MS);
    due = ((tx->Changed != FALSE) || (tx->SinceMs >= BCM_STATUS_CYCLE_MS)) ? TRUE : FALSE;
    if (due != FALSE)
    {
        tx->Changed = FALSE;
        tx->SinceMs = 0u;
    }
    return due;
}

/** A sliding item at rest in its closed position. */
static void Bcm_ItemInit(Bcm_ItemType *item, sint16 speed)
{
    item->Pos = 0;
    item->Target = 0;
    item->Speed = speed;
    item->Switch = MovableItemSwitch_INACTIVE;
}

/** zone.simulation: the item moves towards a position in percent at its speed. */
static void Bcm_ItemMoveTo(Bcm_ItemType *item, sint16 percent)
{
    item->Target = (sint16)(percent * 100);
}

/** Whether a switch value opens the item. */
static boolean Bcm_SwitchOpens(uint8 switchState)
{
    return ((switchState == MovableItemSwitch_OPEN) || (switchState == MovableItemSwitch_ONE_SHOT_OPEN)) ? TRUE : FALSE;
}

/**
 * zone.simulation: a switch moves the item to its end (OPEN, ONE_SHOT_OPEN: open; CLOSE,
 * ONE_SHOT_CLOSE: closed); INACTIVE stops it where it is. The status reports the switch while the
 * item moves and INACTIVE again once it stops.
 */
static void Bcm_ItemSwitch(Bcm_ItemType *item, uint8 switchState)
{
    item->Switch = switchState;
    if (Bcm_SwitchOpens(switchState) != FALSE)
    {
        Bcm_ItemMoveTo(item, 100);
    }
    else if ((switchState == MovableItemSwitch_CLOSE) || (switchState == MovableItemSwitch_ONE_SHOT_CLOSE))
    {
        Bcm_ItemMoveTo(item, 0);
    }
    else
    {
        item->Target = item->Pos;
    }
}

/** zone.simulation: one 10 ms step of a sliding item (its position in 0.01 %). */
static void Bcm_ItemStep(Bcm_ItemType *item)
{
    if (item->Pos < item->Target)
    {
        item->Pos = (sint16)(item->Pos + item->Speed);
        if (item->Pos > item->Target)
        {
            item->Pos = item->Target;
        }
    }
    else if (item->Pos > item->Target)
    {
        item->Pos = (sint16)(item->Pos - item->Speed);
        if (item->Pos < item->Target)
        {
            item->Pos = item->Target;
        }
    }
    else
    {
        item->Switch = MovableItemSwitch_INACTIVE;
    }
}

/** Reports a sliding item into its status members: IsOpen while its position is above 0. */
static void Bcm_ReportFields(const Bcm_ItemType *item, boolean *isOpen, uint8 *position, uint8 *switchState,
                             boolean *changed)
{
    Bcm_SetBool(isOpen, (item->Pos > 0) ? TRUE : FALSE, changed);
    Bcm_Set8(position, (uint8)(item->Pos / 100), changed);
    Bcm_Set8(switchState, item->Switch, changed);
}

/** Reports a sliding item into a MovableItemStatus. */
static void Bcm_ReportItem(const Bcm_ItemType *item, MovableItemStatus *status, boolean *changed)
{
    Bcm_ReportFields(item, &status->IsOpen, &status->Position, &status->SwitchState, changed);
}

/** zone.simulation: one 10 ms step of the actuators. */
static void SouthZoneRearShade_Simulate(void)
{
    Bcm_ItemStep(&SouthZoneRearShade_RearShade);
}

/** Takes the model into the status members; a changed member marks the status changed. */
static void SouthZoneRearShade_Report(void)
{
    Bcm_ReportItem(&SouthZoneRearShade_RearShade, &SouthZoneRearShade_CabinRearShade, &SouthZoneRearShade_CabinRearShadeTx.Changed);
}

/** zone.status: writes the status when it changed or is due. */
static void SouthZoneRearShade_WriteStatus(void)
{
    if (Bcm_TxDue(&SouthZoneRearShade_CabinRearShadeTx) != FALSE)
    {
        (void)Rte_Write_CabinRearShadeStatus_Status(SouthZoneRearShade_CabinRearShade);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** SouthZoneRearShade_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) SouthZoneRearShade_Init(void)
{
    /* CabinRearShade */
    Bcm_ItemInit(&SouthZoneRearShade_RearShade, BCM_SPEED_SHADE);
    SouthZoneRearShade_CabinRearShadeTx.Changed = TRUE;
    SouthZoneRearShade_Log("SouthZoneRearShade started: CabinRearShade of the SouthZone, SOME/IP instance id 3");
}

/** SouthZoneRearShade_Main (TimingEvent 10 ms): the actuators, the status. */
FUNC(void, RTE_APPL_CODE) SouthZoneRearShade_Main(void)
{
    SouthZoneRearShade_Simulate();
    SouthZoneRearShade_Report();
    SouthZoneRearShade_WriteStatus();
}

/* ---- CabinRearShade: the server runnables of CabinRearShadeCommand ---- */

/** CabinRearShade.SetIsOpen (OperationInvokedEvent): Vehicle.Cabin.RearShade.IsOpen. */
FUNC(void, RTE_APPL_CODE) SouthZoneRearShade_CabinRearShade_SetIsOpen(boolean IsOpen, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_ItemMoveTo(&SouthZoneRearShade_RearShade, (IsOpen != FALSE) ? 100 : 0);
    *Result = result;
    SouthZoneRearShade_LogCommand("CabinRearShade.SetIsOpen", 1u, (sint32)IsOpen, 0, result);
}

/** CabinRearShade.SetPosition (OperationInvokedEvent): Vehicle.Cabin.RearShade.Position. */
FUNC(void, RTE_APPL_CODE) SouthZoneRearShade_CabinRearShade_SetPosition(uint8 Position, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Position > 100u)
    {
        result = CommandResult_OUT_OF_RANGE; /* VSS range 0..100 % */
    }
    else
    {
        Bcm_ItemMoveTo(&SouthZoneRearShade_RearShade, (sint16)Position);
    }
    *Result = result;
    SouthZoneRearShade_LogCommand("CabinRearShade.SetPosition", 1u, (sint32)Position, 0, result);
}

/** CabinRearShade.SetSwitch (OperationInvokedEvent): Vehicle.Cabin.RearShade.Switch. */
FUNC(void, RTE_APPL_CODE) SouthZoneRearShade_CabinRearShade_SetSwitch(MovableItemSwitchType SwitchState, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (SwitchState > MovableItemSwitch_ONE_SHOT_OPEN)
    {
        result = CommandResult_OUT_OF_RANGE; /* not a VSS switch value */
    }
    else
    {
        Bcm_ItemSwitch(&SouthZoneRearShade_RearShade, SwitchState);
    }
    *Result = result;
    SouthZoneRearShade_LogCommand("CabinRearShade.SetSwitch", 1u, (sint32)SwitchState, 0, result);
}

#define SouthZoneRearShade_STOP_SEC_CODE
#include "SouthZoneRearShade_MemMap.h"
