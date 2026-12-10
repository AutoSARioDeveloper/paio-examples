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
 * \file SwcNodeMonitor.h
 * \brief Component-local declarations of 'SwcNodeMonitor' (developer-owned).
 *
 * Runnable entry-point prototypes are declared by the generated Application
 * Header Rte_SwcNodeMonitor.h — do not re-declare them here.
 */

#if !defined (SWCNODEMONITOR_H)
#define SWCNODEMONITOR_H

/** Step cycles between two backlight requests: 3 s. */
#define SWCNODEMONITOR_BACKLIGHT_CYCLES   (300u)

/** Step cycles before the first self test request (2 s) and between two (10 s). */
#define SWCNODEMONITOR_SELFTEST_FIRST     (200u)
#define SWCNODEMONITOR_SELFTEST_CYCLES    (1000u)

#endif /* !defined (SWCNODEMONITOR_H) */

/***********************************************************************************************************************
 *  END OF FILE: SwcNodeMonitor.h
 **********************************************************************************************************************/
