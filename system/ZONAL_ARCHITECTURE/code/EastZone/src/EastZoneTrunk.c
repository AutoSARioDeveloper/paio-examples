/* EastZoneTrunk.c - BodyTrunk of the EastZone (right side of the vehicle (passenger side)), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 2) of the service BodyTrunk,
 * which the RTE carries over SOME/IP to the Vehicle Computer: front trunk (frunk).
 * its status goes out through the port BodyTrunkStatus (sender-receiver); each operation of its port BodyTrunkCommand (client-server) is served by its own runnable.
 * EastZoneTrunk_Main (10 ms) simulates its actuators, writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "EBCM", context "TRNK").
 *
 * Software requirements: zone.status, zone.commands, zone.simulation, zone.log.
 */
#include "EastZoneTrunk.h"
#include "Rte_EastZoneTrunk.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static TrunkStatus EastZoneTrunk_BodyTrunk;
static Bcm_TxType EastZoneTrunk_BodyTrunkTx;
static Bcm_ItemType EastZoneTrunk_Trunk;

#define EastZoneTrunk_START_SEC_CODE
#include "EastZoneTrunk_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *EastZoneTrunk_ResultText(CommandResultType result)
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
static void EastZoneTrunk_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void EastZoneTrunk_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void EastZoneTrunk_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZoneTrunk_AddText(&args, text);
    EastZoneTrunk_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void EastZoneTrunk_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZoneTrunk_AddText(&args, "CMD");
    EastZoneTrunk_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    EastZoneTrunk_AddText(&args, EastZoneTrunk_ResultText(result));
    EastZoneTrunk_Send(&args, buffer);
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

/** zone.simulation: one 10 ms step of the actuators. */
static void EastZoneTrunk_Simulate(void)
{
    Bcm_ItemStep(&EastZoneTrunk_Trunk);
}

/** Takes the model into the status members; a changed member marks the status changed. */
static void EastZoneTrunk_Report(void)
{
    Bcm_ReportFields(&EastZoneTrunk_Trunk, &EastZoneTrunk_BodyTrunk.IsOpen, &EastZoneTrunk_BodyTrunk.Position, &EastZoneTrunk_BodyTrunk.SwitchState, &EastZoneTrunk_BodyTrunkTx.Changed);
}

/** zone.status: writes the status when it changed or is due. */
static void EastZoneTrunk_WriteStatus(void)
{
    if (Bcm_TxDue(&EastZoneTrunk_BodyTrunkTx) != FALSE)
    {
        (void)Rte_Write_BodyTrunkStatus_Status(EastZoneTrunk_BodyTrunk);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** EastZoneTrunk_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) EastZoneTrunk_Init(void)
{
    /* BodyTrunk */
    Bcm_ItemInit(&EastZoneTrunk_Trunk, BCM_SPEED_TRUNK);
    EastZoneTrunk_BodyTrunkTx.Changed = TRUE;
    EastZoneTrunk_Log("EastZoneTrunk started: BodyTrunk of the EastZone, SOME/IP instance id 2");
}

/** EastZoneTrunk_Main (TimingEvent 10 ms): the actuators, the status. */
FUNC(void, RTE_APPL_CODE) EastZoneTrunk_Main(void)
{
    EastZoneTrunk_Simulate();
    EastZoneTrunk_Report();
    EastZoneTrunk_WriteStatus();
}

/* ---- BodyTrunk: the server runnables of BodyTrunkCommand ---- */

/** BodyTrunk.SetIsOpen (OperationInvokedEvent): Vehicle.Body.Trunk.{instance}.IsOpen. */
FUNC(void, RTE_APPL_CODE) EastZoneTrunk_BodyTrunk_SetIsOpen(boolean IsOpen, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if ((IsOpen != FALSE) && (EastZoneTrunk_BodyTrunk.IsLocked != FALSE))
    {
        result = CommandResult_REJECTED; /* a locked trunk does not open */
    }
    else
    {
        Bcm_ItemMoveTo(&EastZoneTrunk_Trunk, (IsOpen != FALSE) ? 100 : 0);
    }
    *Result = result;
    EastZoneTrunk_LogCommand("BodyTrunk.SetIsOpen", 1u, (sint32)IsOpen, 0, result);
}

/** BodyTrunk.SetPosition (OperationInvokedEvent): Vehicle.Body.Trunk.{instance}.Position. */
FUNC(void, RTE_APPL_CODE) EastZoneTrunk_BodyTrunk_SetPosition(uint8 Position, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Position > 100u)
    {
        result = CommandResult_OUT_OF_RANGE; /* VSS range 0..100 % */
    }
    else if ((Position > 0u) && (EastZoneTrunk_BodyTrunk.IsLocked != FALSE))
    {
        result = CommandResult_REJECTED; /* a locked trunk does not open */
    }
    else
    {
        Bcm_ItemMoveTo(&EastZoneTrunk_Trunk, (sint16)Position);
    }
    *Result = result;
    EastZoneTrunk_LogCommand("BodyTrunk.SetPosition", 1u, (sint32)Position, 0, result);
}

/** BodyTrunk.SetSwitch (OperationInvokedEvent): Vehicle.Body.Trunk.{instance}.Switch. */
FUNC(void, RTE_APPL_CODE) EastZoneTrunk_BodyTrunk_SetSwitch(MovableItemSwitchType SwitchState, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (SwitchState > MovableItemSwitch_ONE_SHOT_OPEN)
    {
        result = CommandResult_OUT_OF_RANGE; /* not a VSS switch value */
    }
    else if ((Bcm_SwitchOpens(SwitchState) != FALSE) && (EastZoneTrunk_BodyTrunk.IsLocked != FALSE))
    {
        result = CommandResult_REJECTED; /* a locked trunk does not open */
    }
    else
    {
        Bcm_ItemSwitch(&EastZoneTrunk_Trunk, SwitchState);
    }
    *Result = result;
    EastZoneTrunk_LogCommand("BodyTrunk.SetSwitch", 1u, (sint32)SwitchState, 0, result);
}

/** BodyTrunk.SetIsLocked (OperationInvokedEvent): Vehicle.Body.Trunk.{instance}.IsLocked. */
FUNC(void, RTE_APPL_CODE) EastZoneTrunk_BodyTrunk_SetIsLocked(boolean IsLocked, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_SetBool(&EastZoneTrunk_BodyTrunk.IsLocked, (IsLocked != FALSE) ? TRUE : FALSE, &EastZoneTrunk_BodyTrunkTx.Changed);
    *Result = result;
    EastZoneTrunk_LogCommand("BodyTrunk.SetIsLocked", 1u, (sint32)IsLocked, 0, result);
}

/** BodyTrunk.SetIsLightOn (OperationInvokedEvent): Vehicle.Body.Trunk.{instance}.IsLightOn. */
FUNC(void, RTE_APPL_CODE) EastZoneTrunk_BodyTrunk_SetIsLightOn(boolean IsLightOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_SetBool(&EastZoneTrunk_BodyTrunk.IsLightOn, (IsLightOn != FALSE) ? TRUE : FALSE, &EastZoneTrunk_BodyTrunkTx.Changed);
    *Result = result;
    EastZoneTrunk_LogCommand("BodyTrunk.SetIsLightOn", 1u, (sint32)IsLightOn, 0, result);
}

#define EastZoneTrunk_STOP_SEC_CODE
#include "EastZoneTrunk_MemMap.h"
