/* WestZoneBodyConfiguration.h - component-local declarations of WestZoneBodyConfiguration, the software component of the
 * WestZone controller that provides VehicleBodyConfiguration (ZONAL_ARCH example).
 *
 * The runnable entry points are declared by the generated Application Header Rte_WestZoneBodyConfiguration.h. This
 * header holds what the component's own source uses: the transmission bookkeeping of its status, the
 * actuator model and the constants of the software requirements.
 */
#if !defined (WESTZONEBODYCONFIGURATION_H)
#define WESTZONEBODYCONFIGURATION_H

#include "Rte_Type.h"

/* The period of the 10 ms runnable WestZoneBodyConfiguration_Main (its TimingEvent). */
#define BCM_TICK_MS                 (10u)
/* zone.status: a status is written when a member changed and at least every 200 ms. */
#define BCM_STATUS_CYCLE_MS         (200u)
/* zone.scenario: the scenario repeats every 120 s. */
#define BCM_SCENARIO_PERIOD_MS      (120000u)

/* zone.simulation: the speeds of the sliding items in percent per second, which is also their step
 * in 0.01 % per 10 ms tick. */
#define BCM_SPEED_WINDOW            (20)
#define BCM_SPEED_DOOR              (25)
#define BCM_SPEED_TRUNK             (25)
#define BCM_SPEED_SUNROOF           (15)
#define BCM_SPEED_SHADE             (20)

/* zone.log: the ids of this component's Dlt context ("WBCM" / "BCFG", the Dlt configuration). */
#define BCM_DLT_APP_ID              (0x5742434Du)
#define BCM_DLT_CONTEXT_ID          (0x42434647u)
/* The longest text of a log message. */
#define BCM_LOG_TEXT_MAX            (96u)

/** The transmission bookkeeping of one status: changed since its last write, and the time since. */
typedef struct
{
    boolean Changed;
    uint16 SinceMs;
} Bcm_TxType;

/**
 * A sliding item (door, window, shade, trunk, hood, sunroof). Its position is kept in 0.01 % so that
 * it moves by its speed on every tick; the status reports whole percents.
 */
typedef struct
{
    sint16 Pos;
    sint16 Target;
    sint16 Speed;
    uint8 Switch;
} Bcm_ItemType;

#endif /* !defined (WESTZONEBODYCONFIGURATION_H) */
