/* EastZoneMirror.c - BodyMirror of the EastZone (right side of the vehicle (passenger side)), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 2) of the service BodyMirror,
 * which the RTE carries over SOME/IP to the Vehicle Computer: passenger side mirror (right).
 * its status goes out through the port BodyMirrorStatus (sender-receiver); each operation of its port BodyMirrorCommand (client-server) is served by its own runnable.
 * EastZoneMirror_Main (10 ms) writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "EBCM", context "MIRR").
 *
 * Software requirements: zone.status, zone.commands, zone.log.
 */
#include "EastZoneMirror.h"
#include "Rte_EastZoneMirror.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static MirrorStatus EastZoneMirror_BodyMirror;
static Bcm_TxType EastZoneMirror_BodyMirrorTx;

#define EastZoneMirror_START_SEC_CODE
#include "EastZoneMirror_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *EastZoneMirror_ResultText(CommandResultType result)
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
static void EastZoneMirror_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void EastZoneMirror_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void EastZoneMirror_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZoneMirror_AddText(&args, text);
    EastZoneMirror_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void EastZoneMirror_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZoneMirror_AddText(&args, "CMD");
    EastZoneMirror_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    EastZoneMirror_AddText(&args, EastZoneMirror_ResultText(result));
    EastZoneMirror_Send(&args, buffer);
}

/* ---- helpers --------------------------------------------------------------------------------------- */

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

/** zone.status: writes the status when it changed or is due. */
static void EastZoneMirror_WriteStatus(void)
{
    if (Bcm_TxDue(&EastZoneMirror_BodyMirrorTx) != FALSE)
    {
        (void)Rte_Write_BodyMirrorStatus_Status(EastZoneMirror_BodyMirror);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** EastZoneMirror_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) EastZoneMirror_Init(void)
{
    EastZoneMirror_BodyMirrorTx.Changed = TRUE;
    EastZoneMirror_Log("EastZoneMirror started: BodyMirror of the EastZone, SOME/IP instance id 2");
}

/** EastZoneMirror_Main (TimingEvent 10 ms): the status. */
FUNC(void, RTE_APPL_CODE) EastZoneMirror_Main(void)
{
    EastZoneMirror_WriteStatus();
}

/* ---- BodyMirror: the server runnables of BodyMirrorCommand ---- */

/** BodyMirror.SetTilt (OperationInvokedEvent): Vehicle.Body.Mirrors.{side}.Tilt. */
FUNC(void, RTE_APPL_CODE) EastZoneMirror_BodyMirror_SetTilt(sint8 Tilt, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if ((Tilt < -100) || (Tilt > 100))
    {
        result = CommandResult_OUT_OF_RANGE; /* VSS range -100..100 % */
    }
    else
    {
        Bcm_SetS8(&EastZoneMirror_BodyMirror.Tilt, Tilt, &EastZoneMirror_BodyMirrorTx.Changed);
    }
    *Result = result;
    EastZoneMirror_LogCommand("BodyMirror.SetTilt", 1u, (sint32)Tilt, 0, result);
}

/** BodyMirror.SetYaw (OperationInvokedEvent): Vehicle.Body.Mirrors.{side}.Yaw. */
FUNC(void, RTE_APPL_CODE) EastZoneMirror_BodyMirror_SetYaw(sint8 Yaw, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if ((Yaw < -100) || (Yaw > 100))
    {
        result = CommandResult_OUT_OF_RANGE; /* VSS range -100..100 % */
    }
    else
    {
        Bcm_SetS8(&EastZoneMirror_BodyMirror.Yaw, Yaw, &EastZoneMirror_BodyMirrorTx.Changed);
    }
    *Result = result;
    EastZoneMirror_LogCommand("BodyMirror.SetYaw", 1u, (sint32)Yaw, 0, result);
}

/** BodyMirror.SetIsHeatingOn (OperationInvokedEvent): Vehicle.Body.Mirrors.{side}.IsHeatingOn. */
FUNC(void, RTE_APPL_CODE) EastZoneMirror_BodyMirror_SetIsHeatingOn(boolean IsHeatingOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_SetBool(&EastZoneMirror_BodyMirror.IsHeatingOn, (IsHeatingOn != FALSE) ? TRUE : FALSE, &EastZoneMirror_BodyMirrorTx.Changed);
    *Result = result;
    EastZoneMirror_LogCommand("BodyMirror.SetIsHeatingOn", 1u, (sint32)IsHeatingOn, 0, result);
}

/** BodyMirror.SetIsLocked (OperationInvokedEvent): Vehicle.Body.Mirrors.{side}.IsLocked. */
FUNC(void, RTE_APPL_CODE) EastZoneMirror_BodyMirror_SetIsLocked(boolean IsLocked, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_SetBool(&EastZoneMirror_BodyMirror.IsLocked, (IsLocked != FALSE) ? TRUE : FALSE, &EastZoneMirror_BodyMirrorTx.Changed);
    *Result = result;
    EastZoneMirror_LogCommand("BodyMirror.SetIsLocked", 1u, (sint32)IsLocked, 0, result);
}

/** BodyMirror.SetIsFolded (OperationInvokedEvent): Vehicle.Body.Mirrors.{side}.IsFolded. */
FUNC(void, RTE_APPL_CODE) EastZoneMirror_BodyMirror_SetIsFolded(boolean IsFolded, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_SetBool(&EastZoneMirror_BodyMirror.IsFolded, (IsFolded != FALSE) ? TRUE : FALSE, &EastZoneMirror_BodyMirrorTx.Changed);
    *Result = result;
    EastZoneMirror_LogCommand("BodyMirror.SetIsFolded", 1u, (sint32)IsFolded, 0, result);
}

#define EastZoneMirror_STOP_SEC_CODE
#include "EastZoneMirror_MemMap.h"
