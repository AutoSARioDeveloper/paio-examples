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
 * \file SwcSwitchInput.h
 * \brief Component-local declarations of 'SwcSwitchInput' (developer-owned).
 *
 * Runnable entry-point prototypes are declared by the generated Application
 * Header Rte_SwcSwitchInput.h — do not re-declare them here.
 */

#if !defined (SWCSWITCHINPUT_H)
#define SWCSWITCHINPUT_H

/** Step cycles one switch position holds: five hundred cycles of 10 ms, 5 s. */
#define SWCSWITCHINPUT_POSITION_CYCLES   (500u)

/** Step cycles of the ON position after which the dim request is sent: 2.5 s. */
#define SWCSWITCHINPUT_DIM_AFTER_CYCLES  (250u)

/** The dim request, percent. */
#define SWCSWITCHINPUT_DIM_LEVEL         (60u)

#endif /* !defined (SWCSWITCHINPUT_H) */

/***********************************************************************************************************************
 *  END OF FILE: SwcSwitchInput.h
 **********************************************************************************************************************/
