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
 * \file SwcReceiver.h
 * \brief Component-local declarations of 'SwcReceiver' (developer-owned).
 *
 * Runnable entry-point prototypes are declared by the generated Application
 * Header Rte_SwcReceiver.h — do not re-declare them here.
 */

#if !defined (SWCRECEIVER_H)
#define SWCRECEIVER_H

/** How far the actual value moves toward the setpoint in one step cycle (100 ms), in
 *  units of 0.01: 1.00. */
#define SWCRECEIVER_STEP               (100u)

/** Step cycles between two status lines: ten cycles, 1 s. */
#define SWCRECEIVER_STATUS_CYCLES      (10u)

#endif /* !defined (SWCRECEIVER_H) */

/***********************************************************************************************************************
 *  END OF FILE: SwcReceiver.h
 **********************************************************************************************************************/
