/**
 * \file EastDoorCtrl.c
 * \brief Application software component 'EastDoorCtrl': the front-right door of the EAST_ZONE.
 *
 * Provides the service Door (instance Provider_Door_FR) through the RTE:
 *  - EastDoor_Main  (TimingEvent 1 s)          : requests FULL communication, sends the lock state.
 *  - EastDoor_Open  (OperationInvokedEvent Open) : unlocks the door when the request is for DOOR_FR.
 *  - EastDoor_Close (OperationInvokedEvent Close): locks the door when the request is for DOOR_FR.
 */

#include "EastDoorCtrl.h"
#include "Rte_EastDoorCtrl.h"

/* The door this zone serves. */
#define EASTDOOR_POSITION DOOR_FR

/* ComM_ModeType 2 = COMM_FULL_COMMUNICATION (SWS_ComM_00672; the BSW macro is not visible here). */
#define ZONE_COMM_FULL ((ComM_ModeType)2u)

/* The lock state of the door: locked at power-up. */
static DoorStatus EastDoor_LockState = LockOn;

/** Entry point of RunnableEntity 'EastDoor_Main' (every 1 s). */
FUNC(void, RTE_APPL_CODE) EastDoor_Main(void)
{
    /* The zone's network: FULL communication as the ComM user EastZone. */
    (void)Rte_Call_UR_EastZone_RequestComMode(ZONE_COMM_FULL);
    (void)Rte_Write_DoorStatus_LockStatus(EastDoor_LockState);
}

/** Server runnable of the operation Open. */
FUNC(void, RTE_APPL_CODE) EastDoor_Open(DoorDirection position, P2VAR(boolean, AUTOMATIC, RTE_APPL_DATA) success)
{
    if (position == EASTDOOR_POSITION)
    {
        EastDoor_LockState = LockOff;
        (void)Rte_Write_DoorStatus_LockStatus(EastDoor_LockState);
        *success = TRUE;
    }
    else
    {
        *success = FALSE;
    }
}

/** Server runnable of the operation Close. */
FUNC(void, RTE_APPL_CODE) EastDoor_Close(DoorDirection position, P2VAR(boolean, AUTOMATIC, RTE_APPL_DATA) success)
{
    if (position == EASTDOOR_POSITION)
    {
        EastDoor_LockState = LockOn;
        (void)Rte_Write_DoorStatus_LockStatus(EastDoor_LockState);
        *success = TRUE;
    }
    else
    {
        *success = FALSE;
    }
}
