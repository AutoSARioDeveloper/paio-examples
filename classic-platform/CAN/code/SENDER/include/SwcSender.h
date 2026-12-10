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
 * \file SwcSender.h
 * \brief Component-local declarations of 'SwcSender' (developer-owned).
 *
 * Runnable entry-point prototypes are declared by the generated Application
 * Header Rte_SwcSender.h — do not re-declare them here.
 */

#if !defined (SWCSENDER_H)
#define SWCSENDER_H

/** Step cycles (100 ms each) one setpoint is held before the next: fifty cycles, 5 s. */
#define SWCSENDER_SETPOINT_CYCLES    (50u)

/** Step cycles between two status lines: ten cycles, 1 s. */
#define SWCSENDER_STATUS_CYCLES      (10u)

/** The setpoints sent in turn, in units of 0.01 (20.00, 50.00, 35.00, 65.00). At 1.00 per
 *  100 ms RECEIVER reaches each of them within the 5 s it is held. */
#define SWCSENDER_SETPOINTS          { 2000u, 5000u, 3500u, 6500u }
#define SWCSENDER_SETPOINT_COUNT     (4u)

#endif /* !defined (SWCSENDER_H) */

/***********************************************************************************************************************
 *  END OF FILE: SwcSender.h
 **********************************************************************************************************************/
