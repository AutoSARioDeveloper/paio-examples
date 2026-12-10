/* FrontMotorMonitor.h - component-local declarations of FrontMotorMonitor, a software component of the edge ECU
 * FrontDriveUnit (front axle) on WestZone's CAN FD bus (ZONAL_ARCH example).
 *
 * The runnable entry points are declared by the generated Application Header Rte_FrontMotorMonitor.h.
 */
#if !defined (FRONTMOTORMONITOR_H)
#define FRONTMOTORMONITOR_H

#include "Rte_Type.h"

/* edge.log: the ids of this component's Dlt context ("FDRV" / "MMON", the Dlt configuration). */
#define EDGE_DLT_APP_ID             (0x46445256u)
#define EDGE_DLT_CONTEXT_ID         (0x4D4D4F4Eu)
/* The longest text of a log message. */
#define EDGE_LOG_TEXT_MAX           (96u)

#endif /* !defined (FRONTMOTORMONITOR_H) */
