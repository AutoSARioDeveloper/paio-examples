/* ChargePortControl.h - component-local declarations of ChargePortControl, a software component of the edge ECU
 * ChargeControl (rear right charging port) on EastZone's CAN FD bus (ZONAL_ARCH example).
 *
 * The runnable entry points are declared by the generated Application Header Rte_ChargePortControl.h.
 */
#if !defined (CHARGEPORTCONTROL_H)
#define CHARGEPORTCONTROL_H

#include "Rte_Type.h"

/* edge.log: the ids of this component's Dlt context ("CHGC" / "PORT", the Dlt configuration). */
#define EDGE_DLT_APP_ID             (0x43484743u)
#define EDGE_DLT_CONTEXT_ID         (0x504F5254u)
/* The longest text of a log message. */
#define EDGE_LOG_TEXT_MAX           (96u)

#endif /* !defined (CHARGEPORTCONTROL_H) */
