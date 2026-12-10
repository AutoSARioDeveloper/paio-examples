/* EastZoneInteriorLight.c - CabinLight of the EastZone (right side of the vehicle (passenger side)), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 2) of the service CabinLight,
 * which the RTE carries over SOME/IP to the Vehicle Computer: passenger side spotlights (rows 1-4) and ambient lights (rows 1-2), dome light, glove box light, interactive light bar, cabin light sensor.
 * its status goes out through the port CabinLightStatus (sender-receiver); each operation of its port CabinLightCommand (client-server) is served by its own runnable.
 * EastZoneInteriorLight_Main (10 ms) reads the exterior light intensity (the port AmbientLight), writes the status.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "EBCM", context "INTL").
 *
 * Software requirements: zone.status, zone.commands, zone.log.
 */
#include "EastZoneInteriorLight.h"
#include "Rte_EastZoneInteriorLight.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */
static CabinLightStatus EastZoneInteriorLight_CabinLight;
static Bcm_TxType EastZoneInteriorLight_CabinLightTx;
/* the exterior light intensity the rain and light sensor gives (the port AmbientLight) */
static float32 EastZoneInteriorLight_ExteriorLightIntensity;

#define EastZoneInteriorLight_START_SEC_CODE
#include "EastZoneInteriorLight_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** The text of a command result, for the log. */
static const char *EastZoneInteriorLight_ResultText(CommandResultType result)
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
static void EastZoneInteriorLight_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void EastZoneInteriorLight_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void EastZoneInteriorLight_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZoneInteriorLight_AddText(&args, text);
    EastZoneInteriorLight_Send(&args, buffer);
}

/** zone.log: a command the component received (its arguments) and the result it answered. */
static void EastZoneInteriorLight_LogCommand(const char *operation, uint8 count, sint32 arg0, sint32 arg1, CommandResultType result)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    EastZoneInteriorLight_AddText(&args, "CMD");
    EastZoneInteriorLight_AddText(&args, operation);
    if (count > 0u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg0);
    }
    if (count > 1u)
    {
        (void)PRTE_DltArg_AddSint32(&args, arg1);
    }
    EastZoneInteriorLight_AddText(&args, EastZoneInteriorLight_ResultText(result));
    EastZoneInteriorLight_Send(&args, buffer);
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

/* ---- the service ------------------------------------------------------------------------------- */

/** The status of one spotlight row. */
static ConfigurableLightStatus *EastZoneInteriorLight_Spotlight(SpotlightRowType row)
{
    ConfigurableLightStatus *light;

    if (row == SpotlightRow_ROW1)
    {
        light = &EastZoneInteriorLight_CabinLight.Spotlight.Row1;
    }
    else if (row == SpotlightRow_ROW2)
    {
        light = &EastZoneInteriorLight_CabinLight.Spotlight.Row2;
    }
    else if (row == SpotlightRow_ROW3)
    {
        light = &EastZoneInteriorLight_CabinLight.Spotlight.Row3;
    }
    else
    {
        light = &EastZoneInteriorLight_CabinLight.Spotlight.Row4;
    }
    return light;
}

/** The status of one ambient light row. */
static ConfigurableLightStatus *EastZoneInteriorLight_AmbientLight(AmbientLightRowType row)
{
    return (row == AmbientLightRow_ROW1) ? &EastZoneInteriorLight_CabinLight.AmbientLight.Row1 : &EastZoneInteriorLight_CabinLight.AmbientLight.Row2;
}

/** Takes the model into the status members; a changed member marks the status changed. */
static void EastZoneInteriorLight_Report(void)
{
    /* the cabin light sensor perceives the exterior light through the windows */
    Bcm_Set8(&EastZoneInteriorLight_CabinLight.PerceivedAmbientLight, (uint8)(EastZoneInteriorLight_ExteriorLightIntensity + 0.5f), &EastZoneInteriorLight_CabinLightTx.Changed);
}

/** zone.status: writes the status when it changed or is due. */
static void EastZoneInteriorLight_WriteStatus(void)
{
    if (Bcm_TxDue(&EastZoneInteriorLight_CabinLightTx) != FALSE)
    {
        (void)Rte_Write_CabinLightStatus_Status(EastZoneInteriorLight_CabinLight);
    }
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** EastZoneInteriorLight_Init (InitEvent): the initial state of the component; its status goes out on the first tick. */
FUNC(void, RTE_APPL_CODE) EastZoneInteriorLight_Init(void)
{
    /* CabinLight */
    EastZoneInteriorLight_CabinLight.Spotlight.Row1.Intensity = 100u;
    EastZoneInteriorLight_CabinLight.Spotlight.Row1.Color.Red = 255u;
    EastZoneInteriorLight_CabinLight.Spotlight.Row1.Color.Green = 255u;
    EastZoneInteriorLight_CabinLight.Spotlight.Row1.Color.Blue = 255u;
    EastZoneInteriorLight_CabinLight.Spotlight.Row2.Intensity = 100u;
    EastZoneInteriorLight_CabinLight.Spotlight.Row2.Color.Red = 255u;
    EastZoneInteriorLight_CabinLight.Spotlight.Row2.Color.Green = 255u;
    EastZoneInteriorLight_CabinLight.Spotlight.Row2.Color.Blue = 255u;
    EastZoneInteriorLight_CabinLight.Spotlight.Row3.Intensity = 100u;
    EastZoneInteriorLight_CabinLight.Spotlight.Row3.Color.Red = 255u;
    EastZoneInteriorLight_CabinLight.Spotlight.Row3.Color.Green = 255u;
    EastZoneInteriorLight_CabinLight.Spotlight.Row3.Color.Blue = 255u;
    EastZoneInteriorLight_CabinLight.Spotlight.Row4.Intensity = 100u;
    EastZoneInteriorLight_CabinLight.Spotlight.Row4.Color.Red = 255u;
    EastZoneInteriorLight_CabinLight.Spotlight.Row4.Color.Green = 255u;
    EastZoneInteriorLight_CabinLight.Spotlight.Row4.Color.Blue = 255u;
    EastZoneInteriorLight_CabinLight.AmbientLight.Row1.Intensity = 100u;
    EastZoneInteriorLight_CabinLight.AmbientLight.Row1.Color.Red = 255u;
    EastZoneInteriorLight_CabinLight.AmbientLight.Row1.Color.Green = 255u;
    EastZoneInteriorLight_CabinLight.AmbientLight.Row1.Color.Blue = 255u;
    EastZoneInteriorLight_CabinLight.AmbientLight.Row2.Intensity = 100u;
    EastZoneInteriorLight_CabinLight.AmbientLight.Row2.Color.Red = 255u;
    EastZoneInteriorLight_CabinLight.AmbientLight.Row2.Color.Green = 255u;
    EastZoneInteriorLight_CabinLight.AmbientLight.Row2.Color.Blue = 255u;
    EastZoneInteriorLight_CabinLight.InteractiveLightBar.Intensity = 100u;
    EastZoneInteriorLight_CabinLight.InteractiveLightBar.Color.Red = 255u;
    EastZoneInteriorLight_CabinLight.InteractiveLightBar.Color.Green = 255u;
    EastZoneInteriorLight_CabinLight.InteractiveLightBar.Color.Blue = 255u;
    EastZoneInteriorLight_CabinLightTx.Changed = TRUE;
    EastZoneInteriorLight_Log("EastZoneInteriorLight started: CabinLight of the EastZone, SOME/IP instance id 2");
}

/** EastZoneInteriorLight_Main (TimingEvent 10 ms): the exterior light, the status. */
FUNC(void, RTE_APPL_CODE) EastZoneInteriorLight_Main(void)
{
    (void)Rte_Read_AmbientLight_LightIntensity(&EastZoneInteriorLight_ExteriorLightIntensity);
    EastZoneInteriorLight_Report();
    EastZoneInteriorLight_WriteStatus();
}

/* ---- CabinLight: the server runnables of CabinLightCommand ---- */

/** CabinLight.SetIsDomeOn (OperationInvokedEvent): Vehicle.Cabin.Light.IsDomeOn. */
FUNC(void, RTE_APPL_CODE) EastZoneInteriorLight_CabinLight_SetIsDomeOn(boolean IsDomeOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_SetBool(&EastZoneInteriorLight_CabinLight.IsDomeOn, (IsDomeOn != FALSE) ? TRUE : FALSE, &EastZoneInteriorLight_CabinLightTx.Changed);
    *Result = result;
    EastZoneInteriorLight_LogCommand("CabinLight.SetIsDomeOn", 1u, (sint32)IsDomeOn, 0, result);
}

/** CabinLight.SetIsGloveBoxOn (OperationInvokedEvent): Vehicle.Cabin.Light.IsGloveBoxOn. */
FUNC(void, RTE_APPL_CODE) EastZoneInteriorLight_CabinLight_SetIsGloveBoxOn(boolean IsGloveBoxOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_SetBool(&EastZoneInteriorLight_CabinLight.IsGloveBoxOn, (IsGloveBoxOn != FALSE) ? TRUE : FALSE, &EastZoneInteriorLight_CabinLightTx.Changed);
    *Result = result;
    EastZoneInteriorLight_LogCommand("CabinLight.SetIsGloveBoxOn", 1u, (sint32)IsGloveBoxOn, 0, result);
}

/** CabinLight.SetInteractiveLightBarIsLightOn (OperationInvokedEvent): Vehicle.Cabin.Light.InteractiveLightBar.IsLightOn. */
FUNC(void, RTE_APPL_CODE) EastZoneInteriorLight_CabinLight_SetInteractiveLightBarIsLightOn(boolean IsLightOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_SetBool(&EastZoneInteriorLight_CabinLight.InteractiveLightBar.IsLightOn, (IsLightOn != FALSE) ? TRUE : FALSE, &EastZoneInteriorLight_CabinLightTx.Changed);
    *Result = result;
    EastZoneInteriorLight_LogCommand("CabinLight.SetInteractiveLightBarIsLightOn", 1u, (sint32)IsLightOn, 0, result);
}

/** CabinLight.SetInteractiveLightBarIntensity (OperationInvokedEvent): Vehicle.Cabin.Light.InteractiveLightBar.Intensity. */
FUNC(void, RTE_APPL_CODE) EastZoneInteriorLight_CabinLight_SetInteractiveLightBarIntensity(uint8 Intensity, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if ((Intensity < 1u) || (Intensity > 100u))
    {
        result = CommandResult_OUT_OF_RANGE; /* VSS range 1..100 % */
    }
    else
    {
        Bcm_Set8(&EastZoneInteriorLight_CabinLight.InteractiveLightBar.Intensity, Intensity, &EastZoneInteriorLight_CabinLightTx.Changed);
    }
    *Result = result;
    EastZoneInteriorLight_LogCommand("CabinLight.SetInteractiveLightBarIntensity", 1u, (sint32)Intensity, 0, result);
}

/** CabinLight.SetInteractiveLightBarColor (OperationInvokedEvent): Vehicle.Cabin.Light.InteractiveLightBar.Color. */
FUNC(void, RTE_APPL_CODE) EastZoneInteriorLight_CabinLight_SetInteractiveLightBarColor(P2CONST(RgbColor, AUTOMATIC, RTE_APPL_DATA) Color, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    Bcm_Set8(&EastZoneInteriorLight_CabinLight.InteractiveLightBar.Color.Red, Color->Red, &EastZoneInteriorLight_CabinLightTx.Changed);
    Bcm_Set8(&EastZoneInteriorLight_CabinLight.InteractiveLightBar.Color.Green, Color->Green, &EastZoneInteriorLight_CabinLightTx.Changed);
    Bcm_Set8(&EastZoneInteriorLight_CabinLight.InteractiveLightBar.Color.Blue, Color->Blue, &EastZoneInteriorLight_CabinLightTx.Changed);
    *Result = result;
    EastZoneInteriorLight_LogCommand("CabinLight.SetInteractiveLightBarColor", 1u, (sint32)(((uint32)Color->Red << 16) | ((uint32)Color->Green << 8) | (uint32)Color->Blue), 0, result);
}

/** CabinLight.SetInteractiveLightBarEffect (OperationInvokedEvent): Vehicle.Cabin.Light.InteractiveLightBar.Effect. */
FUNC(void, RTE_APPL_CODE) EastZoneInteriorLight_CabinLight_SetInteractiveLightBarEffect(LightBarEffectType Effect, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Effect > LightBarEffect_WELCOME)
    {
        result = CommandResult_OUT_OF_RANGE; /* not a VSS light bar effect */
    }
    else
    {
        Bcm_Set8(&EastZoneInteriorLight_CabinLight.InteractiveLightBar.Effect, Effect, &EastZoneInteriorLight_CabinLightTx.Changed);
    }
    *Result = result;
    EastZoneInteriorLight_LogCommand("CabinLight.SetInteractiveLightBarEffect", 1u, (sint32)Effect, 0, result);
}

/** CabinLight.SetSpotlightIsLightOn (OperationInvokedEvent): Vehicle.Cabin.Light.Spotlight.{spotRow}.{side}.IsLightOn. */
FUNC(void, RTE_APPL_CODE) EastZoneInteriorLight_CabinLight_SetSpotlightIsLightOn(SpotlightRowType Row, boolean IsLightOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Row > SpotlightRow_ROW4)
    {
        result = CommandResult_OUT_OF_RANGE; /* rows 1 to 4 */
    }
    else
    {
        Bcm_SetBool(&EastZoneInteriorLight_Spotlight(Row)->IsLightOn, (IsLightOn != FALSE) ? TRUE : FALSE, &EastZoneInteriorLight_CabinLightTx.Changed);
    }
    *Result = result;
    EastZoneInteriorLight_LogCommand("CabinLight.SetSpotlightIsLightOn", 2u, (sint32)Row, (sint32)IsLightOn, result);
}

/** CabinLight.SetSpotlightIntensity (OperationInvokedEvent): Vehicle.Cabin.Light.Spotlight.{spotRow}.{side}.Intensity. */
FUNC(void, RTE_APPL_CODE) EastZoneInteriorLight_CabinLight_SetSpotlightIntensity(SpotlightRowType Row, uint8 Intensity, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Row > SpotlightRow_ROW4)
    {
        result = CommandResult_OUT_OF_RANGE; /* rows 1 to 4 */
    }
    else if ((Intensity < 1u) || (Intensity > 100u))
    {
        result = CommandResult_OUT_OF_RANGE; /* VSS range 1..100 % */
    }
    else
    {
        Bcm_Set8(&EastZoneInteriorLight_Spotlight(Row)->Intensity, Intensity, &EastZoneInteriorLight_CabinLightTx.Changed);
    }
    *Result = result;
    EastZoneInteriorLight_LogCommand("CabinLight.SetSpotlightIntensity", 2u, (sint32)Row, (sint32)Intensity, result);
}

/** CabinLight.SetSpotlightColor (OperationInvokedEvent): Vehicle.Cabin.Light.Spotlight.{spotRow}.{side}.Color. */
FUNC(void, RTE_APPL_CODE) EastZoneInteriorLight_CabinLight_SetSpotlightColor(SpotlightRowType Row, P2CONST(RgbColor, AUTOMATIC, RTE_APPL_DATA) Color, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Row > SpotlightRow_ROW4)
    {
        result = CommandResult_OUT_OF_RANGE; /* rows 1 to 4 */
    }
    else
    {
        Bcm_Set8(&EastZoneInteriorLight_Spotlight(Row)->Color.Red, Color->Red, &EastZoneInteriorLight_CabinLightTx.Changed);
        Bcm_Set8(&EastZoneInteriorLight_Spotlight(Row)->Color.Green, Color->Green, &EastZoneInteriorLight_CabinLightTx.Changed);
        Bcm_Set8(&EastZoneInteriorLight_Spotlight(Row)->Color.Blue, Color->Blue, &EastZoneInteriorLight_CabinLightTx.Changed);
    }
    *Result = result;
    EastZoneInteriorLight_LogCommand("CabinLight.SetSpotlightColor", 2u, (sint32)Row, (sint32)(((uint32)Color->Red << 16) | ((uint32)Color->Green << 8) | (uint32)Color->Blue), result);
}

/** CabinLight.SetAmbientLightIsLightOn (OperationInvokedEvent): Vehicle.Cabin.Light.AmbientLight.{ambientRow}.{side}.IsLightOn. */
FUNC(void, RTE_APPL_CODE) EastZoneInteriorLight_CabinLight_SetAmbientLightIsLightOn(AmbientLightRowType Row, boolean IsLightOn, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Row > AmbientLightRow_ROW2)
    {
        result = CommandResult_OUT_OF_RANGE; /* rows 1 and 2 */
    }
    else
    {
        Bcm_SetBool(&EastZoneInteriorLight_AmbientLight(Row)->IsLightOn, (IsLightOn != FALSE) ? TRUE : FALSE, &EastZoneInteriorLight_CabinLightTx.Changed);
    }
    *Result = result;
    EastZoneInteriorLight_LogCommand("CabinLight.SetAmbientLightIsLightOn", 2u, (sint32)Row, (sint32)IsLightOn, result);
}

/** CabinLight.SetAmbientLightIntensity (OperationInvokedEvent): Vehicle.Cabin.Light.AmbientLight.{ambientRow}.{side}.Intensity. */
FUNC(void, RTE_APPL_CODE) EastZoneInteriorLight_CabinLight_SetAmbientLightIntensity(AmbientLightRowType Row, uint8 Intensity, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Row > AmbientLightRow_ROW2)
    {
        result = CommandResult_OUT_OF_RANGE; /* rows 1 and 2 */
    }
    else if ((Intensity < 1u) || (Intensity > 100u))
    {
        result = CommandResult_OUT_OF_RANGE; /* VSS range 1..100 % */
    }
    else
    {
        Bcm_Set8(&EastZoneInteriorLight_AmbientLight(Row)->Intensity, Intensity, &EastZoneInteriorLight_CabinLightTx.Changed);
    }
    *Result = result;
    EastZoneInteriorLight_LogCommand("CabinLight.SetAmbientLightIntensity", 2u, (sint32)Row, (sint32)Intensity, result);
}

/** CabinLight.SetAmbientLightColor (OperationInvokedEvent): Vehicle.Cabin.Light.AmbientLight.{ambientRow}.{side}.Color. */
FUNC(void, RTE_APPL_CODE) EastZoneInteriorLight_CabinLight_SetAmbientLightColor(AmbientLightRowType Row, P2CONST(RgbColor, AUTOMATIC, RTE_APPL_DATA) Color, P2VAR(CommandResultType, AUTOMATIC, RTE_APPL_DATA) Result)
{
    CommandResultType result = CommandResult_ACCEPTED;

    if (Row > AmbientLightRow_ROW2)
    {
        result = CommandResult_OUT_OF_RANGE; /* rows 1 and 2 */
    }
    else
    {
        Bcm_Set8(&EastZoneInteriorLight_AmbientLight(Row)->Color.Red, Color->Red, &EastZoneInteriorLight_CabinLightTx.Changed);
        Bcm_Set8(&EastZoneInteriorLight_AmbientLight(Row)->Color.Green, Color->Green, &EastZoneInteriorLight_CabinLightTx.Changed);
        Bcm_Set8(&EastZoneInteriorLight_AmbientLight(Row)->Color.Blue, Color->Blue, &EastZoneInteriorLight_CabinLightTx.Changed);
    }
    *Result = result;
    EastZoneInteriorLight_LogCommand("CabinLight.SetAmbientLightColor", 2u, (sint32)Row, (sint32)(((uint32)Color->Red << 16) | ((uint32)Color->Green << 8) | (uint32)Color->Blue), result);
}

#define EastZoneInteriorLight_STOP_SEC_CODE
#include "EastZoneInteriorLight_MemMap.h"
