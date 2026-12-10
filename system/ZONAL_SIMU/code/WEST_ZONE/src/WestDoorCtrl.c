/**
 * \file WestDoorCtrl.c
 * \brief Application software component 'WestDoorCtrl': the front-left door of the WEST_ZONE.
 *
 * Provides the service Door (instance Provider_Door_FL) through the RTE:
 *  - WestDoor_Main  (TimingEvent 1 s)          : requests FULL communication, sends the lock state.
 *  - WestDoor_Open  (OperationInvokedEvent Open) : unlocks the door when the request is for DOOR_FL.
 *  - WestDoor_Close (OperationInvokedEvent Close): locks the door when the request is for DOOR_FL.
 */

#include "WestDoorCtrl.h"
#include "Rte_WestDoorCtrl.h"

/* The door this zone serves. */
#define WESTDOOR_POSITION DOOR_FL

/* ComM_ModeType 2 = COMM_FULL_COMMUNICATION (SWS_ComM_00672; the BSW macro is not visible here). */
#define ZONE_COMM_FULL ((ComM_ModeType)2u)

/* The lock state of the door: locked at power-up. */
static DoorStatus WestDoor_LockState = LockOn;

/** Entry point of RunnableEntity 'WestDoor_Main' (every 1 s). */
FUNC(void, RTE_APPL_CODE) WestDoor_Main(void)
{
    /* The zone's network: FULL communication as the ComM user WestZone. */
    (void)Rte_Call_UR_WestZone_RequestComMode(ZONE_COMM_FULL);
    (void)Rte_Write_DoorStatus_LockStatus(WestDoor_LockState);
}

/** Server runnable of the operation Open. */
FUNC(void, RTE_APPL_CODE) WestDoor_Open(DoorDirection position, P2VAR(boolean, AUTOMATIC, RTE_APPL_DATA) success)
{
    if (position == WESTDOOR_POSITION)
    {
        WestDoor_LockState = LockOff;
        (void)Rte_Write_DoorStatus_LockStatus(WestDoor_LockState);
        *success = TRUE;
    }
    else
    {
        *success = FALSE;
    }
}

/** Server runnable of the operation Close. */
FUNC(void, RTE_APPL_CODE) WestDoor_Close(DoorDirection position, P2VAR(boolean, AUTOMATIC, RTE_APPL_DATA) success)
{
    if (position == WESTDOOR_POSITION)
    {
        WestDoor_LockState = LockOn;
        (void)Rte_Write_DoorStatus_LockStatus(WestDoor_LockState);
        *success = TRUE;
    }
    else
    {
        *success = FALSE;
    }
}
