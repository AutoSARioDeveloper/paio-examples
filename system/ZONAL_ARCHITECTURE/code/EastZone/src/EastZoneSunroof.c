/* EastZoneSunroof.c - CabinSunroof of the EastZone (right side of the vehicle (passenger side)), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 2) of the service CabinSunroof,
 * which the RTE carries over SOME/IP to the Vehicle Computer: sunroof and sunroof shade.
 * its status goes out through the port CabinSunroofStatus (sender-receiver); each operation of its port CabinSunroofCommand (client-server) is served by its own runnable.
 * EastZoneSunroof_Main (10 ms) simulates its actuators, writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "EBCM", context "SUNR").
 *
 * Software requirements: zone.status, zone.commands, zone.simulation, zone.log.
 */
#include "EastZoneSunroof.h"
#include "Rte_EastZoneSunroof.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static SunroofStatus EastZoneSunroof_CabinSunroof;
static Bcm_TxType EastZoneSunroof_CabinSunroofTx;
/* the sunroof position (VSS: 0 closed, 100 open, -100 fully tilted) and its shade */
static Bcm_ItemType EastZoneSunroof_Sunroof;
static Bcm_ItemType EastZoneSunroof_SunroofShade;

#define EastZoneSunroof_START_SEC_CODE
#include "EastZoneSunroof_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *EastZoneSunroof_ResultText(CommandResultType result)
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
static void EastZoneSunroof_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void EastZoneSunroof_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void EastZoneSunroof_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZoneSunroof_AddText(&args, text);
    EastZoneSunroof_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void EastZoneSunroof_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZoneSunroof_AddText(&args, "CMD");
    EastZoneSunroof_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    EastZoneSunroof_AddText(&args, EastZoneSunroof_ResultText(result));
    EastZoneSunroof_Send(&args, buffer);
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

/** Sets a signed 8-bit status member and marks its status changed. */
static void Bcm_SetS8(sint8 *member, sint8 value, boolean *changed)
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
static void EastZoneSunroof_Simulate(void)
{
    Bcm_ItemStep(&EastZoneSunroof_Sunroof);
    Bcm_ItemStep(&EastZoneSunroof_SunroofShade);
}

/** Takes the model into the status members; a changed member marks the status changed. */
static void EastZoneSunroof_Report(void)
{
    Bcm_SetS8(&EastZoneSunroof_CabinSunroof.Position, (sint8)(EastZoneSunroof_Sunroof.Pos / 100), &EastZoneSunroof_CabinSunroofTx.Changed);
    Bcm_Set8(&EastZoneSunroof_CabinSunroof.SwitchState, EastZoneSunroof_Sunroof.Switch, &EastZoneSunroof_CabinSunroofTx.Changed);
    Bcm_ReportItem(&EastZoneSunroof_SunroofShade, &EastZoneSunroof_CabinSunroof.Shade, &EastZoneSunroof_CabinSunroofTx.Changed);
}

/** zone.status: writes the status when it changed or is due. */
static void EastZoneSunroof_WriteStatus(void)
{
    if (Bcm_TxDue(&EastZoneSunroof_CabinSunroofTx) != FALSE)
    {
        (void)Rte_Write_CabinSunroofStatus_Status(EastZoneSunroof_CabinSunroof);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** EastZoneSunroof_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) EastZoneSunroof_Init(void)
{
    /* CabinSunroof */
    Bcm_ItemInit(&EastZoneSunroof_Sunroof, BCM_SPEED_SUNROOF);
    Bcm_ItemInit(&EastZoneSunroof_SunroofShade, BCM_SPEED_SHADE);
    EastZoneSunroof_CabinSunroofTx.Changed = TRUE;
    EastZoneSunroof_Log("EastZoneSunroof started: CabinSunroof of the EastZone, SOME/IP instance id 2");
}

/** EastZoneSunroof_Main (TimingEvent 10 ms): the actuators, the status. */
FUNC(void, RTE_APPL_CODE) EastZoneSunroof_Main(void)
{
    EastZoneSunroof_Simulate();
    EastZoneSunroof_Report();
    EastZoneSunroof_WriteStatus();
}

/* ---- CabinSunroof: the server runnables of CabinSunroofCommand ---- */

/** CabinSunroof.SetSwitch (OperationInvokedEvent): Vehicle.Cabin.Sunroof.Switch. */
FUNC(void, RTE_APPL_CODE) EastZoneSunroof_CabinSunroof_SetSwitch(SunroofSwitchType SwitchState, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (SwitchState > SunroofSwitch_TILT_DOWN)
    {
        result = CommandResult_OUT_OF_RANGE; /* not a VSS sunroof switch value */
    }
    else
    {
        if (SwitchState == SunroofSwitch_TILT_UP)
        {
            EastZoneSunroof_Sunroof.Switch = SwitchState;
            Bcm_ItemMoveTo(&EastZoneSunroof_Sunroof, -100);
        }
        else if (SwitchState == SunroofSwitch_TILT_DOWN)
        {
            EastZoneSunroof_Sunroof.Switch = SwitchState;
            Bcm_ItemMoveTo(&EastZoneSunroof_Sunroof, 0);
        }
        else
        {
            /* INACTIVE, CLOSE, OPEN and the one-shot values are those of MovableItemSwitchType */
            Bcm_ItemSwitch(&EastZoneSunroof_Sunroof, SwitchState);
        }
    }
    *Result = result;
    EastZoneSunroof_LogCommand("CabinSunroof.SetSwitch", 1u, (sint32)SwitchState, 0, result);
}

/** CabinSunroof.SetShadeIsOpen (OperationInvokedEvent): Vehicle.Cabin.Sunroof.Shade.IsOpen. */
FUNC(void, RTE_APPL_CODE) EastZoneSunroof_CabinSunroof_SetShadeIsOpen(boolean IsOpen, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_ItemMoveTo(&EastZoneSunroof_SunroofShade, (IsOpen != FALSE) ? 100 : 0);
    *Result = result;
    EastZoneSunroof_LogCommand("CabinSunroof.SetShadeIsOpen", 1u, (sint32)IsOpen, 0, result);
}

/** CabinSunroof.SetShadePosition (OperationInvokedEvent): Vehicle.Cabin.Sunroof.Shade.Position. */
FUNC(void, RTE_APPL_CODE) EastZoneSunroof_CabinSunroof_SetShadePosition(uint8 Position, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Position > 100u)
    {
        result = CommandResult_OUT_OF_RANGE; /* VSS range 0..100 % */
    }
    else
    {
        Bcm_ItemMoveTo(&EastZoneSunroof_SunroofShade, (sint16)Position);
    }
    *Result = result;
    EastZoneSunroof_LogCommand("CabinSunroof.SetShadePosition", 1u, (sint32)Position, 0, result);
}

/** CabinSunroof.SetShadeSwitch (OperationInvokedEvent): Vehicle.Cabin.Sunroof.Shade.Switch. */
FUNC(void, RTE_APPL_CODE) EastZoneSunroof_CabinSunroof_SetShadeSwitch(MovableItemSwitchType SwitchState, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (SwitchState > MovableItemSwitch_ONE_SHOT_OPEN)
    {
        result = CommandResult_OUT_OF_RANGE; /* not a VSS switch value */
    }
    else
    {
        Bcm_ItemSwitch(&EastZoneSunroof_SunroofShade, SwitchState);
    }
    *Result = result;
    EastZoneSunroof_LogCommand("CabinSunroof.SetShadeSwitch", 1u, (sint32)SwitchState, 0, result);
}

#define EastZoneSunroof_STOP_SEC_CODE
#include "EastZoneSunroof_MemMap.h"
