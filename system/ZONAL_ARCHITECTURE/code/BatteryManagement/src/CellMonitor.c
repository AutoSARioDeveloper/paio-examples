/* CellMonitor.c - Cell voltages and temperatures of the 96 cells in series. (BatteryManagement, traction battery under the floor), ZONAL_ARCH example.
 *
 * CellMonitor_Main (10 ms) derives the cell voltages from the pack voltage, heats the cells with the current and writes the cell frame.
 * CAN frames (on EastZone's CAN FD bus): writes BmsCell.
 * Links inside BatteryManagement: takes PackState.
 * The log lines go through the Log and Trace service port RpDltLog as verbose messages (application
 * "BMSC", context "CELL").
 */
#include "CellMonitor.h"
#include "Rte_CellMonitor.h"
#include "PRTE_DltArg.h"

/* ---- the model ---------------------------------------------------------------------------------- */
static float32 CellMonitor_Temperature;

#define CellMonitor_START_SEC_CODE
#include "CellMonitor_MemMap.h"

/* ---- log ----------------------------------------------------------------------------------------- */

/** Appends a text argument (at most EDGE_LOG_TEXT_MAX characters). */
static void CellMonitor_AddText(PRTE_DltArgBuilderType *args, const char *text)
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
    CellMonitor_AddText(&args, text);
    (void)PRTE_DltArg_AddSint32(&args, value);
    logInfo.argCount = args.ArgCount;
    logInfo.logLevel = DLT_LOG_INFO;
    logInfo.options = 0u;
    logInfo.contextId = EDGE_DLT_CONTEXT_ID;
    logInfo.appId = EDGE_DLT_APP_ID;
    (void)Rte_Call_RpDltLog_SendLogMessage(&logInfo, buffer, args.Length);
}

/* ---- helpers --------------------------------------------------------------------------------------- */

/** A float32 rounded to the nearest uint16, held inside its range. */
static uint16 Edge_ToU16(float32 value)
{
    uint16 result;

    if (value <= 0.0f)
    {
        result = 0u;
    }
    else if (value >= 65535.0f)
    {
        result = 65535u;
    }
    else
    {
        result = (uint16)(value + 0.5f);
    }
    return result;
}

/** A float32 rounded to the nearest uint8, held inside its range. */
static uint8 Edge_ToU8(float32 value)
{
    uint8 result;

    if (value <= 0.0f)
    {
        result = 0u;
    }
    else if (value >= 255.0f)
    {
        result = 255u;
    }
    else
    {
        result = (uint8)(value + 0.5f);
    }
    return result;
}

/* ---- runnables ------------------------------------------------------------------------------- */

/** CellMonitor_Init (InitEvent): the initial state of the component. */
FUNC(void, RTE_APPL_CODE) CellMonitor_Init(void)
{
    CellMonitor_Temperature = 25.0f;
    Edge_LogValue("CellMonitor started on BatteryManagement", 0);
}

/** CellMonitor_Main (TimingEvent 10 ms): derives the cell voltages from the pack voltage, heats the cells with the current and writes the cell frame. */
FUNC(void, RTE_APPL_CODE) CellMonitor_Main(void)
{
    float32 PackState_StateOfCharge = 0.0f;
    float32 PackState_Current = 0.0f;
    float32 PackState_Voltage = 0.0f;

    (void)Rte_Read_PackState_StateOfCharge(&PackState_StateOfCharge);
    (void)Rte_Read_PackState_Current(&PackState_Current);
    (void)Rte_Read_PackState_Voltage(&PackState_Voltage);

    float32 current = PackState_Current;
    float32 cell = PackState_Voltage / 96.0f;

    /* edge.cells: I^2 R heating into 450000 J/K, cooling 0.002 per second towards 25 degC */
    CellMonitor_Temperature = CellMonitor_Temperature + ((((current * current * 0.06f) / 450000.0f) - (0.002f * (CellMonitor_Temperature - 25.0f))) * 0.01f);

    (void)Rte_Write_BmsCell_CellVoltageMin(Edge_ToU16((cell - 0.004f / 0.001f)));
    (void)Rte_Write_BmsCell_CellVoltageMax(Edge_ToU16((cell + 0.006f / 0.001f)));
    (void)Rte_Write_BmsCell_CellIdMin(17u);
    (void)Rte_Write_BmsCell_CellIdMax(63u);
    (void)Rte_Write_BmsCell_TemperatureMin(Edge_ToU8(((CellMonitor_Temperature - 1.5f + 40.0f) / 0.5f)));
    (void)Rte_Write_BmsCell_TemperatureMax(Edge_ToU8(((CellMonitor_Temperature + 2.0f + 40.0f) / 0.5f)));
    (void)Rte_Write_BmsCell_TemperatureAverage(Edge_ToU8(((CellMonitor_Temperature + 40.0f) / 0.5f)));
}

#define CellMonitor_STOP_SEC_CODE
#include "CellMonitor_MemMap.h"
