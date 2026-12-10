/* ParkingBrakeControl.h - component-local declarations of ParkingBrakeControl, a software component of the edge ECU
 * ParkingBrake (rear axle, brake calipers) on SouthZone's CAN FD bus (ZONAL_ARCH example).
 *
 * The runnable entry points are declared by the generated Application Header Rte_ParkingBrakeControl.h.
 */
#if !defined (PARKINGBRAKECONTROL_H)
#define PARKINGBRAKECONTROL_H

#include "Rte_Type.h"

/* edge.log: the ids of this component's Dlt context ("EPBC" / "EPBC", the Dlt configuration). */
#define EDGE_DLT_APP_ID             (0x45504243u)
#define EDGE_DLT_CONTEXT_ID         (0x45504243u)
/* The longest text of a log message. */
#define EDGE_LOG_TEXT_MAX           (96u)

#endif /* !defined (PARKINGBRAKECONTROL_H) */
