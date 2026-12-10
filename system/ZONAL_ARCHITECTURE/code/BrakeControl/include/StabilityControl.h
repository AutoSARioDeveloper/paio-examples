/* StabilityControl.h - component-local declarations of StabilityControl, a software component of the edge ECU
 * BrakeControl (front of the vehicle, brake booster) on WestZone's CAN FD bus (ZONAL_ARCH example).
 *
 * The runnable entry points are declared by the generated Application Header Rte_StabilityControl.h.
 */
#if !defined (STABILITYCONTROL_H)
#define STABILITYCONTROL_H

#include "Rte_Type.h"

/* edge.log: the ids of this component's Dlt context ("BRKC" / "STAB", the Dlt configuration). */
#define EDGE_DLT_APP_ID             (0x42524B43u)
#define EDGE_DLT_CONTEXT_ID         (0x53544142u)
/* The longest text of a log message. */
#define EDGE_LOG_TEXT_MAX           (96u)

#endif /* !defined (STABILITYCONTROL_H) */
