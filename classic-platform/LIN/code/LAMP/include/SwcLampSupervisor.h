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
 * \file SwcLampSupervisor.h
 * \brief Component-local declarations of 'SwcLampSupervisor' (developer-owned).
 *
 * Runnable entry-point prototypes are declared by the generated Application
 * Header Rte_SwcLampSupervisor.h — do not re-declare them here.
 */

#if !defined (SWCLAMPSUPERVISOR_H)
#define SWCLAMPSUPERVISOR_H

/** Step cycles a self test takes: 200 ms. */
#define SWCLAMPSUPERVISOR_TEST_CYCLES   (20u)

/** The result code of a self test: this bit and the number of the request. */
#define SWCLAMPSUPERVISOR_RESULT_BIT    (0x80u)

#endif /* !defined (SWCLAMPSUPERVISOR_H) */

/***********************************************************************************************************************
 *  END OF FILE: SwcLampSupervisor.h
 **********************************************************************************************************************/
