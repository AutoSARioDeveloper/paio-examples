/* WestZoneDoor.c - CabinDoor of the WestZone (left side of the vehicle (driver side)), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 1) of the service CabinDoor,
 * which the RTE carries over SOME/IP to the Vehicle Computer: Row1 and Row2 doors of the driver side (left).
 * its status goes out through the port CabinDoorStatus (sender-receiver); each operation of its port CabinDoorCommand (client-server) is served by its own runnable.
 * WestZoneDoor_Main (10 ms) simulates its scenario stimuli on the zone's scenario clock (the port ScenarioClock), simulates its actuators, writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "WBCM", context "DOOR").
 *
 * Software requirements: zone.status, zone.commands, zone.simulation, zone.scenario, zone.log.
 */
#include "WestZoneDoor.h"
#include "Rte_WestZoneDoor.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static CabinDoorStatus WestZoneDoor_CabinDoor;
static Bcm_TxType WestZoneDoor_CabinDoorTx;
static Bcm_ItemType WestZoneDoor_Door[2];
static Bcm_ItemType WestZoneDoor_Window[2];
static Bcm_ItemType WestZoneDoor_DoorShade[2];

/* zone.scenario: the time of the zone's scenario clock this component has simulated up to (ms) */
static uint32 WestZoneDoor_ScenarioMs;

#define WestZoneDoor_START_SEC_CODE
#include "WestZoneDoor_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *WestZoneDoor_ResultText(CommandResultType result)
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
static void WestZoneDoor_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void WestZoneDoor_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void WestZoneDoor_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    WestZoneDoor_AddText(&args, text);
    WestZoneDoor_Send(&args, buffer);
}

/** zone.log: a scenario stimulus, with its time in seconds. */
static void WestZoneDoor_LogStep(uint32 seconds, const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    WestZoneDoor_AddText(&args, "SCENARIO");
    (void)PRTE_DltArg_AddUint32(&args, seconds);
    WestZoneDoor_AddText(&args, text);
    WestZoneDoor_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void WestZoneDoor_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    WestZoneDoor_AddText(&args, "CMD");
    WestZoneDoor_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    WestZoneDoor_AddText(&args, WestZoneDoor_ResultText(result));
    WestZoneDoor_Send(&args, buffer);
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

/* ---- the service ------------------------------------------------------------------------------- */

/** The status of one door row (DoorRow_ROW1 or DoorRow_ROW2). */
static DoorStatus *WestZoneDoor_DoorRow(DoorRowType row)
{
    return (row == DoorRow_ROW1) ? &WestZoneDoor_CabinDoor.Row1 : &WestZoneDoor_CabinDoor.Row2;
}

/* ---- the scenario ------------------------------------------------------------------------------ */

/**
 * zone.scenario: the steps of the WestZone this component simulates, every 120 s of the zone's
 * scenario clock (the port ScenarioClock, 0 until the scenario starts). Every 10 ms of the clock is
 * simulated once, also when the clock moved by more than one tick since the last run.
 */
static void WestZoneDoor_Scenario(void)
{
    uint32 now = 0u;
    uint32 t;

    (void)Rte_Read_ScenarioClock_ElapsedMs(&now);
    while (WestZoneDoor_ScenarioMs < now)
    {
        WestZoneDoor_ScenarioMs += BCM_TICK_MS;
        t = WestZoneDoor_ScenarioMs % BCM_SCENARIO_PERIOD_MS;
        switch (t)
        {
        case 5000u:
            WestZoneDoor_LogStep(5u, "The driver opens the driver door (Row1 DriverSide).");
            if (WestZoneDoor_CabinDoor.Row1.IsLocked != FALSE)
            {
                WestZoneDoor_Log("SCENARIO the driver door is locked: it stays closed");
            }
            else
            {
                Bcm_ItemMoveTo(&WestZoneDoor_Door[DoorRow_ROW1], 100);
            }
            break;
        case 9000u:
            WestZoneDoor_LogStep(9u, "The driver door closes.");
            Bcm_ItemMoveTo(&WestZoneDoor_Door[DoorRow_ROW1], 0);
            break;
        case 115000u:
            WestZoneDoor_LogStep(115u, "The driver door opens; it closes at 118 s.");
            if (WestZoneDoor_CabinDoor.Row1.IsLocked != FALSE)
            {
                WestZoneDoor_Log("SCENARIO the driver door is locked: it stays closed");
            }
            else
            {
                Bcm_ItemMoveTo(&WestZoneDoor_Door[DoorRow_ROW1], 100);
            }
            break;
        case 118000u:
            WestZoneDoor_LogStep(118u, "The driver door closes.");
            Bcm_ItemMoveTo(&WestZoneDoor_Door[DoorRow_ROW1], 0);
            break;
        default:
            break;
        }
    }
}

/** zone.simulation: one 10 ms step of the actuators. */
static void WestZoneDoor_Simulate(void)
{
    uint8 row;

    for (row = 0u; row < 2u; row++)
    {
        Bcm_ItemStep(&WestZoneDoor_Door[row]);
        Bcm_ItemStep(&WestZoneDoor_Window[row]);
        Bcm_ItemStep(&WestZoneDoor_DoorShade[row]);
    }
}

/** Takes the model into the status members; a changed member marks the status changed. */
static void WestZoneDoor_Report(void)
{
    uint8 row;

    for (row = 0u; row < 2u; row++)
    {
        DoorStatus *door = WestZoneDoor_DoorRow(row);

        Bcm_ReportFields(&WestZoneDoor_Door[row], &door->IsOpen, &door->Position, &door->SwitchState, &WestZoneDoor_CabinDoorTx.Changed);
        Bcm_ReportItem(&WestZoneDoor_Window[row], &door->Window, &WestZoneDoor_CabinDoorTx.Changed);
        Bcm_ReportItem(&WestZoneDoor_DoorShade[row], &door->Shade, &WestZoneDoor_CabinDoorTx.Changed);
    }
}

/** zone.status: writes the status when it changed or is due. */
static void WestZoneDoor_WriteStatus(void)
{
    if (Bcm_TxDue(&WestZoneDoor_CabinDoorTx) != FALSE)
    {
        (void)Rte_Write_CabinDoorStatus_Status(WestZoneDoor_CabinDoor);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** WestZoneDoor_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) WestZoneDoor_Init(void)
{
    uint8 row;

    /* CabinDoor */
    for (row = 0u; row < 2u; row++)
    {
        Bcm_ItemInit(&WestZoneDoor_Door[row], BCM_SPEED_DOOR);
        Bcm_ItemInit(&WestZoneDoor_Window[row], BCM_SPEED_WINDOW);
        Bcm_ItemInit(&WestZoneDoor_DoorShade[row], BCM_SPEED_SHADE);
    }
    /* the child safety lock of the rear doors is set in the workshop */
    WestZoneDoor_CabinDoor.Row1.IsChildLockActive = FALSE;
    WestZoneDoor_CabinDoor.Row2.IsChildLockActive = TRUE;
    WestZoneDoor_CabinDoorTx.Changed = TRUE;
    WestZoneDoor_ScenarioMs = 0u;
    WestZoneDoor_Log("WestZoneDoor started: CabinDoor of the WestZone, SOME/IP instance id 1");
}

/** WestZoneDoor_Main (TimingEvent 10 ms): the scenario, the actuators, the status. */
FUNC(void, RTE_APPL_CODE) WestZoneDoor_Main(void)
{
    WestZoneDoor_Scenario();
    WestZoneDoor_Simulate();
    WestZoneDoor_Report();
    WestZoneDoor_WriteStatus();
}

/* ---- CabinDoor: the server runnables of CabinDoorCommand ---- */

/** CabinDoor.SetIsOpen (OperationInvokedEvent): Vehicle.Cabin.Door.{row}.{side}.IsOpen. */
FUNC(void, RTE_APPL_CODE) WestZoneDoor_CabinDoor_SetIsOpen(DoorRowType Row, boolean IsOpen, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Row > DoorRow_ROW2)
    {
        result = CommandResult_OUT_OF_RANGE; /* only rows 1 and 2 */
    }
    else if ((IsOpen != FALSE) && (WestZoneDoor_DoorRow(Row)->IsLocked != FALSE))
    {
        result = CommandResult_REJECTED; /* a locked door does not open */
    }
    else
    {
        Bcm_ItemMoveTo(&WestZoneDoor_Door[Row], (IsOpen != FALSE) ? 100 : 0);
    }
    *Result = result;
    WestZoneDoor_LogCommand("CabinDoor.SetIsOpen", 2u, (sint32)Row, (sint32)IsOpen, result);
}

/** CabinDoor.SetIsLocked (OperationInvokedEvent): Vehicle.Cabin.Door.{row}.{side}.IsLocked. */
FUNC(void, RTE_APPL_CODE) WestZoneDoor_CabinDoor_SetIsLocked(DoorRowType Row, boolean IsLocked, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Row > DoorRow_ROW2)
    {
        result = CommandResult_OUT_OF_RANGE; /* only rows 1 and 2 */
    }
    else
    {
        Bcm_SetBool(&WestZoneDoor_DoorRow(Row)->IsLocked, (IsLocked != FALSE) ? TRUE : FALSE, &WestZoneDoor_CabinDoorTx.Changed);
    }
    *Result = result;
    WestZoneDoor_LogCommand("CabinDoor.SetIsLocked", 2u, (sint32)Row, (sint32)IsLocked, result);
}

/** CabinDoor.SetPosition (OperationInvokedEvent): Vehicle.Cabin.Door.{row}.{side}.Position. */
FUNC(void, RTE_APPL_CODE) WestZoneDoor_CabinDoor_SetPosition(DoorRowType Row, uint8 Position, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Row > DoorRow_ROW2)
    {
        result = CommandResult_OUT_OF_RANGE; /* only rows 1 and 2 */
    }
    else if (Position > 100u)
    {
        result = CommandResult_OUT_OF_RANGE; /* VSS range 0..100 % */
    }
    else if ((Position > 0u) && (WestZoneDoor_DoorRow(Row)->IsLocked != FALSE))
    {
        result = CommandResult_REJECTED; /* a locked door does not open */
    }
    else
    {
        Bcm_ItemMoveTo(&WestZoneDoor_Door[Row], (sint16)Position);
    }
    *Result = result;
    WestZoneDoor_LogCommand("CabinDoor.SetPosition", 2u, (sint32)Row, (sint32)Position, result);
}

/** CabinDoor.SetSwitch (OperationInvokedEvent): Vehicle.Cabin.Door.{row}.{side}.Switch. */
FUNC(void, RTE_APPL_CODE) WestZoneDoor_CabinDoor_SetSwitch(DoorRowType Row, MovableItemSwitchType SwitchState, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Row > DoorRow_ROW2)
    {
        result = CommandResult_OUT_OF_RANGE; /* only rows 1 and 2 */
    }
    else if (SwitchState > MovableItemSwitch_ONE_SHOT_OPEN)
    {
        result = CommandResult_OUT_OF_RANGE; /* not a VSS switch value */
    }
    else if ((Bcm_SwitchOpens(SwitchState) != FALSE) && (WestZoneDoor_DoorRow(Row)->IsLocked != FALSE))
    {
        result = CommandResult_REJECTED; /* a locked door does not open */
    }
    else
    {
        Bcm_ItemSwitch(&WestZoneDoor_Door[Row], SwitchState);
    }
    *Result = result;
    WestZoneDoor_LogCommand("CabinDoor.SetSwitch", 2u, (sint32)Row, (sint32)SwitchState, result);
}

/** CabinDoor.SetWindowIsOpen (OperationInvokedEvent): Vehicle.Cabin.Door.{row}.{side}.Window.IsOpen. */
FUNC(void, RTE_APPL_CODE) WestZoneDoor_CabinDoor_SetWindowIsOpen(DoorRowType Row, boolean IsOpen, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Row > DoorRow_ROW2)
    {
        result = CommandResult_OUT_OF_RANGE; /* only rows 1 and 2 */
    }
    else
    {
        Bcm_ItemMoveTo(&WestZoneDoor_Window[Row], (IsOpen != FALSE) ? 100 : 0);
    }
    *Result = result;
    WestZoneDoor_LogCommand("CabinDoor.SetWindowIsOpen", 2u, (sint32)Row, (sint32)IsOpen, result);
}

/** CabinDoor.SetWindowPosition (OperationInvokedEvent): Vehicle.Cabin.Door.{row}.{side}.Window.Position. */
FUNC(void, RTE_APPL_CODE) WestZoneDoor_CabinDoor_SetWindowPosition(DoorRowType Row, uint8 Position, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Row > DoorRow_ROW2)
    {
        result = CommandResult_OUT_OF_RANGE; /* only rows 1 and 2 */
    }
    else if (Position > 100u)
    {
        result = CommandResult_OUT_OF_RANGE; /* VSS range 0..100 % */
    }
    else
    {
        Bcm_ItemMoveTo(&WestZoneDoor_Window[Row], (sint16)Position);
    }
    *Result = result;
    WestZoneDoor_LogCommand("CabinDoor.SetWindowPosition", 2u, (sint32)Row, (sint32)Position, result);
}

/** CabinDoor.SetWindowSwitch (OperationInvokedEvent): Vehicle.Cabin.Door.{row}.{side}.Window.Switch. */
FUNC(void, RTE_APPL_CODE) WestZoneDoor_CabinDoor_SetWindowSwitch(DoorRowType Row, MovableItemSwitchType SwitchState, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Row > DoorRow_ROW2)
    {
        result = CommandResult_OUT_OF_RANGE; /* only rows 1 and 2 */
    }
    else if (SwitchState > MovableItemSwitch_ONE_SHOT_OPEN)
    {
        result = CommandResult_OUT_OF_RANGE; /* not a VSS switch value */
    }
    else
    {
        Bcm_ItemSwitch(&WestZoneDoor_Window[Row], SwitchState);
    }
    *Result = result;
    WestZoneDoor_LogCommand("CabinDoor.SetWindowSwitch", 2u, (sint32)Row, (sint32)SwitchState, result);
}

/** CabinDoor.SetShadeIsOpen (OperationInvokedEvent): Vehicle.Cabin.Door.{row}.{side}.Shade.IsOpen. */
FUNC(void, RTE_APPL_CODE) WestZoneDoor_CabinDoor_SetShadeIsOpen(DoorRowType Row, boolean IsOpen, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Row > DoorRow_ROW2)
    {
        result = CommandResult_OUT_OF_RANGE; /* only rows 1 and 2 */
    }
    else
    {
        Bcm_ItemMoveTo(&WestZoneDoor_DoorShade[Row], (IsOpen != FALSE) ? 100 : 0);
    }
    *Result = result;
    WestZoneDoor_LogCommand("CabinDoor.SetShadeIsOpen", 2u, (sint32)Row, (sint32)IsOpen, result);
}

/** CabinDoor.SetShadePosition (OperationInvokedEvent): Vehicle.Cabin.Door.{row}.{side}.Shade.Position. */
FUNC(void, RTE_APPL_CODE) WestZoneDoor_CabinDoor_SetShadePosition(DoorRowType Row, uint8 Position, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Row > DoorRow_ROW2)
    {
        result = CommandResult_OUT_OF_RANGE; /* only rows 1 and 2 */
    }
    else if (Position > 100u)
    {
        result = CommandResult_OUT_OF_RANGE; /* VSS range 0..100 % */
    }
    else
    {
        Bcm_ItemMoveTo(&WestZoneDoor_DoorShade[Row], (sint16)Position);
    }
    *Result = result;
    WestZoneDoor_LogCommand("CabinDoor.SetShadePosition", 2u, (sint32)Row, (sint32)Position, result);
}

/** CabinDoor.SetShadeSwitch (OperationInvokedEvent): Vehicle.Cabin.Door.{row}.{side}.Shade.Switch. */
FUNC(void, RTE_APPL_CODE) WestZoneDoor_CabinDoor_SetShadeSwitch(DoorRowType Row, MovableItemSwitchType SwitchState, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Row > DoorRow_ROW2)
    {
        result = CommandResult_OUT_OF_RANGE; /* only rows 1 and 2 */
    }
    else if (SwitchState > MovableItemSwitch_ONE_SHOT_OPEN)
    {
        result = CommandResult_OUT_OF_RANGE; /* not a VSS switch value */
    }
    else
    {
        Bcm_ItemSwitch(&WestZoneDoor_DoorShade[Row], SwitchState);
    }
    *Result = result;
    WestZoneDoor_LogCommand("CabinDoor.SetShadeSwitch", 2u, (sint32)Row, (sint32)SwitchState, result);
}

#define WestZoneDoor_STOP_SEC_CODE
#include "WestZoneDoor_MemMap.h"
