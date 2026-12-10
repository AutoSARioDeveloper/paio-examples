/* WestZoneBodyConfiguration.c - VehicleBodyConfiguration of the WestZone (left side of the vehicle (driver side)), ZONAL_ARCH example.
 *
 * The component provides the zone's instance (instance id 1) of the service VehicleBodyConfiguration,
 * which the RTE carries over SOME/IP to the Vehicle Computer: body configuration (coding data).
 * each operation of its port VehicleBodyConfigurationCommand (client-server) is served by its own runnable.
 * WestZoneBodyConfiguration_Main (10 ms) has no periodic work of its own; the RTE serves the requests of the port VehicleBodyConfigurationCommand in its task.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "WBCM", context "BCFG").
 *
 * Software requirements: zone.commands, zone.log.
 */
#include "WestZoneBodyConfiguration.h"
#include "Rte_WestZoneBodyConfiguration.h"
#include "PRTE_DltArg.h"

/* ---- the model: the status of the service and the actuators behind it --------------------------- */


#define WestZoneBodyConfiguration_START_SEC_CODE
#include "WestZoneBodyConfiguration_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** Appends a text argument (at most BCM_LOG_TEXT_MAX characters). */
static void WestZoneBodyConfiguration_AddText(PRTE_DltArgBuilderType *args, const char *text)
{
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BCM_LOG_TEXT_MAX))
    {
        length++;
    }
    (void)PRTE_DltArg_AddString(args, (const uint8 *)text, length);
}

/** Sends the built arguments as one verbose INFO message of this component. */
static void WestZoneBodyConfiguration_Send(const PRTE_DltArgBuilderType *args, const uint8 *buffer)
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
static void WestZoneBodyConfiguration_Log(const char *text)
{
    Dlt_MessagePayloadType buffer;
    PRTE_DltArgBuilderType args;

    PRTE_DltArg_Begin(&args, buffer, (uint16)sizeof(buffer));
    WestZoneBodyConfiguration_AddText(&args, text);
    WestZoneBodyConfiguration_Send(&args, buffer);
}


/* ---- runnables ------------------------------------------------------------------------------- */

/** WestZoneBodyConfiguration_Init (InitEvent): the initial state of the component. */
FUNC(void, RTE_APPL_CODE) WestZoneBodyConfiguration_Init(void)
{
    WestZoneBodyConfiguration_Log("WestZoneBodyConfiguration started: VehicleBodyConfiguration of the WestZone, SOME/IP instance id 1");
}

/** WestZoneBodyConfiguration_Main (TimingEvent 10 ms): no periodic work of its own; the RTE serves the requests of the
 *  port VehicleBodyConfigurationCommand in the task of this timing event. */
FUNC(void, RTE_APPL_CODE) WestZoneBodyConfiguration_Main(void)
{
}

/* ---- VehicleBodyConfiguration: the server runnables of its getters ---- */

/** VehicleBodyConfiguration.BodyType getter (OperationInvokedEvent): Vehicle.Body.BodyType. */
FUNC(void, RTE_APPL_CODE) WestZoneBodyConfiguration_VehicleBodyConfiguration_BodyType_Get(P2VAR(uint8, AUTOMATIC, RTE_APPL_DATA) value)
{
    uint8 i;

    /* "AB": the ISO 3779 body type code of a saloon / sedan, padded with zero bytes */
    for (i = 0u; i < 32u; i++)
    {
        value[i] = 0u;
    }
    value[0] = (uint8)'A';
    value[1] = (uint8)'B';
    WestZoneBodyConfiguration_Log("GET VehicleBodyConfiguration.BodyType");
}

/** VehicleBodyConfiguration.DoorCount getter (OperationInvokedEvent): Vehicle.Cabin.DoorCount. */
FUNC(void, RTE_APPL_CODE) WestZoneBodyConfiguration_VehicleBodyConfiguration_DoorCount_Get(P2VAR(uint8, AUTOMATIC, RTE_APPL_DATA) value)
{
    *value = 4u;
    WestZoneBodyConfiguration_Log("GET VehicleBodyConfiguration.DoorCount");
}

/** VehicleBodyConfiguration.DriverPosition getter (OperationInvokedEvent): Vehicle.Cabin.DriverPosition. */
FUNC(void, RTE_APPL_CODE) WestZoneBodyConfiguration_VehicleBodyConfiguration_DriverPosition_Get(P2VAR(DriverPositionType, AUTOMATIC, RTE_APPL_DATA) value)
{
    *value = DriverPosition_LEFT;
    WestZoneBodyConfiguration_Log("GET VehicleBodyConfiguration.DriverPosition");
}

/** VehicleBodyConfiguration.SeatRowCount getter (OperationInvokedEvent): Vehicle.Cabin.SeatRowCount. */
FUNC(void, RTE_APPL_CODE) WestZoneBodyConfiguration_VehicleBodyConfiguration_SeatRowCount_Get(P2VAR(uint8, AUTOMATIC, RTE_APPL_DATA) value)
{
    *value = 2u;
    WestZoneBodyConfiguration_Log("GET VehicleBodyConfiguration.SeatRowCount");
}

/** VehicleBodyConfiguration.SeatPosCount getter (OperationInvokedEvent): Vehicle.Cabin.SeatPosCount. */
FUNC(void, RTE_APPL_CODE) WestZoneBodyConfiguration_VehicleBodyConfiguration_SeatPosCount_Get(P2VAR(uint8, AUTOMATIC, RTE_APPL_DATA) value)
{
    value[0] = 2u;
    value[1] = 3u;
    WestZoneBodyConfiguration_Log("GET VehicleBodyConfiguration.SeatPosCount");
}

#define WestZoneBodyConfiguration_STOP_SEC_CODE
#include "WestZoneBodyConfiguration_MemMap.h"
