/***********************************************************************************************************************
 *  COPYRIGHT
 *  -------------------------------------------------------------------------------------------------------------------
 *  Copyright (c) 2026 by PopcornSAR Co.,Ltd. All rights reserved.
 *  This software is copyright protected and proprietary to PopcornSAR Co.,Ltd.
 *  PopcornSAR Co.,Ltd. grants to you only those rights as set out in the license conditions.
 *  All other rights remain with PopcornSAR Co.,Ltd.
 *  -------------------------------------------------------------------------------------------------------------------
 *  *******************************************************************************************************************/

/**
 * \file Actuator.h
 * \brief Component-local declarations of 'Actuator' (developer-owned).
 *
 * Runnable entry-point prototypes are declared by the generated Application
 * Header Rte_Actuator.h — do not re-declare them here.
 */

#if !defined (ACTUATOR_H)
#define ACTUATOR_H

/** ActuatorState values sent in FrmActuatorCommand 0x200. */
#define ACTUATOR_STATE_OFF              (0u)
#define ACTUATOR_STATE_ON               (1u)
#define ACTUATOR_STATE_FAULT            (2u)

/** The actuator switches ON when the average reaches 50.00 (0.01 per bit) and
 *  OFF again when it falls to 45.00: a 5.00 hysteresis keeps it from toggling
 *  around one threshold. */
#define ACTUATOR_ON_THRESHOLD           (5000)
#define ACTUATOR_OFF_THRESHOLD          (4500)

/** Step cycles between two status lines: ten cycles, 1 s. */
#define ACTUATOR_STATUS_CYCLES          (10u)

#endif /* !defined (ACTUATOR_H) */

/***********************************************************************************************************************
 *  END OF FILE: Actuator.h
 **********************************************************************************************************************/
