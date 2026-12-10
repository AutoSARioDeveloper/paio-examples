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
 * \file main.c
 * \brief LAMP — entry point only: the AUTOSAR boot path into EcuM_Init.
 *
 * One host process is one ECU. The rest of the ECU is documented at its owners:
 *   - the STARTUP II boot task: src/EcuM_StartupTask.c
 *   - the Os hooks: src/Os_Callout_Stubs.c
 *   - the EcuM callouts: src/EcuM_Callout_Stubs.c
 *   - the Det development error hook: src/Det_Callbacks.c
 *   - the component SwcLampDriver: src/SwcLampDriver.c
 *   - the component SwcLampSupervisor: src/SwcLampSupervisor.c
 *   - the generated configuration and task bodies: gen/src/
 * Everything after EcuM_Init runs through Os scheduling; the ECU runs until
 * its process is stopped.
 */

#include "EcuM.h"
#include "Console.h"

int main(void)
{
    /* Before Dlt_Init (SWS_BSW_00230): the console carries the line. */
    Console_BootMarker(CONSOLE_TEXT("LAMP"), CONSOLE_TEXT("main: entering EcuM_Init (never returns, SWS_EcuM_02811)"));
    EcuM_Init();

    /* Not reached: EcuM_Init hands control to StartOS. */
    return 0;
}

/***********************************************************************************************************************
 *  END OF FILE: main.c
 **********************************************************************************************************************/
