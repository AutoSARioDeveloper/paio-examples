/* SteeringAssistControl.h - component-local declarations of SteeringAssistControl, a software component of the edge ECU
 * PowerSteering (front axle, steering column) on WestZone's CAN FD bus (ZONAL_ARCH example).
 *
 * The runnable entry points are declared by the generated Application Header Rte_SteeringAssistControl.h.
 */
#if !defined (STEERINGASSISTCONTROL_H)
#define STEERINGASSISTCONTROL_H

#include "Rte_Type.h"

/* edge.log: the ids of this component's Dlt context ("EPSC" / "ASST", the Dlt configuration). */
#define EDGE_DLT_APP_ID             (0x45505343u)
#define EDGE_DLT_CONTEXT_ID         (0x41535354u)
/* The longest text of a log message. */
#define EDGE_LOG_TEXT_MAX           (96u)

#endif /* !defined (STEERINGASSISTCONTROL_H) */
