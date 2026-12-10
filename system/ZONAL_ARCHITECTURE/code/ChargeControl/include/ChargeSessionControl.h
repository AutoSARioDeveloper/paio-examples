/* ChargeSessionControl.h - component-local declarations of ChargeSessionControl, a software component of the edge ECU
 * ChargeControl (rear right charging port) on EastZone's CAN FD bus (ZONAL_ARCH example).
 *
 * The runnable entry points are declared by the generated Application Header Rte_ChargeSessionControl.h.
 */
#if !defined (CHARGESESSIONCONTROL_H)
#define CHARGESESSIONCONTROL_H

#include "Rte_Type.h"

/* edge.log: the ids of this component's Dlt context ("CHGC" / "SESS", the Dlt configuration). */
#define EDGE_DLT_APP_ID             (0x43484743u)
#define EDGE_DLT_CONTEXT_ID         (0x53455353u)
/* The longest text of a log message. */
#define EDGE_LOG_TEXT_MAX           (96u)

#endif /* !defined (CHARGESESSIONCONTROL_H) */
