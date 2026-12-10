/* main.c - the entry point of the BatteryManagement process: the mandatory AUTOSAR boot path (SWS_EcuM_02811).
 * Everything after EcuM_Init happens in the tasks the Os schedules. */
#include "EcuM.h"

int main(void)
{
    EcuM_Init();
    return 0;
}
