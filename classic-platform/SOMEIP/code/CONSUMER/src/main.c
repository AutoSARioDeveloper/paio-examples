/* main.c - the entry point of one ECU process: the mandatory AUTOSAR boot path (SWS_EcuM_02811). */
#include "EcuM.h"

int main(void)
{
    EcuM_Init();
    return 0;
}
