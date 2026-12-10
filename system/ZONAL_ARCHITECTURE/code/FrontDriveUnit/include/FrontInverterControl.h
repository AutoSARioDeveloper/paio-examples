/* FrontInverterControl.h - component-local declarations of FrontInverterControl, a software component of the edge ECU
 * FrontDriveUnit (front axle) on WestZone's CAN FD bus (ZONAL_ARCH example).
 *
 * The runnable entry points are declared by the generated Application Header Rte_FrontInverterControl.h.
 */
#if !defined (FRONTINVERTERCONTROL_H)
#define FRONTINVERTERCONTROL_H

#include "Rte_Type.h"

/* edge.log: the ids of this component's Dlt context ("FDRV" / "INVC", the Dlt configuration). */
#define EDGE_DLT_APP_ID             (0x46445256u)
#define EDGE_DLT_CONTEXT_ID         (0x494E5643u)
/* The longest text of a log message. */
#define EDGE_LOG_TEXT_MAX           (96u)

#endif /* !defined (FRONTINVERTERCONTROL_H) */
