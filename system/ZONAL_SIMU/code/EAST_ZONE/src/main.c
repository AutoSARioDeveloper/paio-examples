/**
 * \file main.c
 * \brief EAST_ZONE: the process entry point. One host process is one ECU.
 *
 * PRTE generates the configuration and the task bodies (gen/src) and the one-shot
 * runnable skeletons in src; main.c is the developer's: it only hands over to EcuM_Init.
 */

#include "EcuM.h"
#include "Console.h"

int main(void)
{
    /* Before Dlt_Init: the console carries the line. */
    Console_BootMarker(CONSOLE_TEXT("EAST_ZONE"), CONSOLE_TEXT("main: entering EcuM_Init"));
    EcuM_Init();

    /* Not reached: EcuM_Init hands control to StartOS. */
    return 0;
}
