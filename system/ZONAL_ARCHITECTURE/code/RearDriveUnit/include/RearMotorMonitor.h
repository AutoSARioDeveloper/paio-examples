/* RearMotorMonitor.h - component-local declarations of RearMotorMonitor, a software component of the edge ECU
 * RearDriveUnit (rear axle) on SouthZone's CAN FD bus (ZONAL_ARCH example).
 *
 * The runnable entry points are declared by the generated Application Header Rte_RearMotorMonitor.h.
 */
#if !defined (REARMOTORMONITOR_H)
#define REARMOTORMONITOR_H

#include "Rte_Type.h"

/* edge.log: the ids of this component's Dlt context ("RDRV" / "MMON", the Dlt configuration). */
#define EDGE_DLT_APP_ID             (0x52445256u)
#define EDGE_DLT_CONTEXT_ID         (0x4D4D4F4Eu)
/* The longest text of a log message. */
#define EDGE_LOG_TEXT_MAX           (96u)

#endif /* !defined (REARMOTORMONITOR_H) */
