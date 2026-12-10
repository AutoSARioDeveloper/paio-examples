/* CellMonitor.h - component-local declarations of CellMonitor, a software component of the edge ECU
 * BatteryManagement (traction battery under the floor) on EastZone's CAN FD bus (ZONAL_ARCH example).
 *
 * The runnable entry points are declared by the generated Application Header Rte_CellMonitor.h.
 */
#if !defined (CELLMONITOR_H)
#define CELLMONITOR_H

#include "Rte_Type.h"

/* edge.log: the ids of this component's Dlt context ("BMSC" / "CELL", the Dlt configuration). */
#define EDGE_DLT_APP_ID             (0x424D5343u)
#define EDGE_DLT_CONTEXT_ID         (0x43454C4Cu)
/* The longest text of a log message. */
#define EDGE_LOG_TEXT_MAX           (96u)

#endif /* !defined (CELLMONITOR_H) */
