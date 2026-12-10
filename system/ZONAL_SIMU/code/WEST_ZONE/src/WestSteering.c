/**
 * \file WestSteering.c
 * \brief Application software component 'WestSteering': the steering gateway of the WEST_ZONE.
 *
 * WestSteering_Main (TimingEvent 100 ms) reads the EPS frame (CAN 0x101: EPS_SteeringAngle,
 * EPS_Status) through the port EpsCan and provides it to the Vehicle Computer as the events
 * SteeringAngle and EpsStatus of the service Steering (instance Provider_Steering, SOME/IP).
 * SteeringAngle: 0.1 deg per bit (signed), EpsStatus: 0 = normal, 1 = fault.
 */

#include "WestSteering.h"
#include "Rte_WestSteering.h"

/** Entry point of RunnableEntity 'WestSteering_Main' (every 100 ms). */
FUNC(void, RTE_APPL_CODE) WestSteering_Main(void)
{
    sint16 angle = 0;
    uint8 status = 0u;

    (void)Rte_Read_EpsCan_SteeringAngle(&angle);
    (void)Rte_Read_EpsCan_EpsStatus(&status);

    (void)Rte_Write_SteeringStatus_SteeringAngle(angle);
    (void)Rte_Write_SteeringStatus_EpsStatus(status);
}
