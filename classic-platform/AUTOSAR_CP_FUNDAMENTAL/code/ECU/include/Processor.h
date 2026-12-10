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
 * \file Processor.h
 * \brief Component-local declarations of 'Processor' (developer-owned).
 *
 * Runnable entry-point prototypes are declared by the generated Application
 * Header Rte_Processor.h — do not re-declare them here.
 */

#if !defined (PROCESSOR_H)
#define PROCESSOR_H

/** Samples in the moving average: eight cycles of 100 ms, 0.8 s. */
#define PROCESSOR_WINDOW_SAMPLES        (8u)

/** Samples the window must hold before the average counts as valid. */
#define PROCESSOR_MIN_SAMPLES           (4u)

/** Step cycles between two status lines: ten cycles, 1 s. */
#define PROCESSOR_STATUS_CYCLES         (10u)

#endif /* !defined (PROCESSOR_H) */

/***********************************************************************************************************************
 *  END OF FILE: Processor.h
 **********************************************************************************************************************/
