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
 * \file Os_Callout_Stubs.c
 * \brief One-shot Os callback skeletons — GENERATED ONCE by prte-gen from
 *        the ECUC FunctionName parameters, DEVELOPER-OWNED afterwards
 *        (scaffold-first rule, example-integrator-code.md par. 1).
 *
 * Fill the bodies with the project's integration logic; keep every body THIN
 * (example-integrator-code.md par. 2). Signatures are SWS-fixed — do not
 * change them. Regeneration never overwrites this file; deleting it and
 * re-running prte-gen re-scaffolds the CURRENT configuration's name set.
 * Names fixed by ISO 17356 (ProtectionHook by SWS_Os_00538), enabled by the project's OsHooks booleans.
 *
 * The hooks print through the console boot marker: inside an Os hook the Dlt
 * cannot carry a message (the hook runs in the kernel's context).
 */

#include "Os.h"
#include "EcuM.h"
#include "Console.h"

#define OS_START_SEC_CALLOUT_CODE_STARTUPHOOK
#include "Os_MemMap.h"
/**
 * System-wide startup hook (OsStartupHook, ECUC_Os_00040): called at the end of the OS initialization, before the scheduler runs.
 */
FUNC(void, OS_APPL_CODE) StartupHook
(
    void
)
{
    Console_BootMarker(CONSOLE_TEXT("RECEIVER"), CONSOLE_TEXT("StartupHook: OS started, the scheduler runs next"));
}
#define OS_STOP_SEC_CALLOUT_CODE_STARTUPHOOK
#include "Os_MemMap.h"

#define OS_START_SEC_CALLOUT_CODE_ERRORHOOK
#include "Os_MemMap.h"
/**
 * System-wide error hook (OsErrorHook, ECUC_Os_00036): called when a system service returns a status other than E_OK.
 */
FUNC(void, OS_APPL_CODE) ErrorHook
(
    StatusType Error
)
{
    OSServiceIdType service = OSErrorGetServiceId();

    Console_BootMarkerU32(CONSOLE_TEXT("RECEIVER"), CONSOLE_TEXT("ErrorHook: OS status"), (uint32)Error);
    Console_BootMarkerU32(CONSOLE_TEXT("RECEIVER"), CONSOLE_TEXT("ErrorHook: OS service"), (uint32)service);
    /* The OSEK error macros (SWS_Os_00439) name the task of a failed
     * activation or event setting; an alarm expiry reports as that activation. */
    switch (service)
    {
    case OSServiceId_ActivateTask:
        Console_BootMarkerU32(CONSOLE_TEXT("RECEIVER"), CONSOLE_TEXT("ErrorHook: task"), (uint32)OSError_ActivateTask_TaskID());
        break;
    case OSServiceId_ChainTask:
        Console_BootMarkerU32(CONSOLE_TEXT("RECEIVER"), CONSOLE_TEXT("ErrorHook: task"), (uint32)OSError_ChainTask_TaskID());
        break;
    case OSServiceId_SetEvent:
        Console_BootMarkerU32(CONSOLE_TEXT("RECEIVER"), CONSOLE_TEXT("ErrorHook: task"), (uint32)OSError_SetEvent_TaskID());
        break;
    default:
        break;
    }
}
#define OS_STOP_SEC_CALLOUT_CODE_ERRORHOOK
#include "Os_MemMap.h"

#define OS_START_SEC_CALLOUT_CODE_SHUTDOWNHOOK
#include "Os_MemMap.h"
/**
 * System-wide shutdown hook (OsShutdownHook, ECUC_Os_00039): called by ShutdownOS before the OS stops. The hook ends the shutdown process by calling EcuM_Shutdown, which performs the OffPostOS sequence and does not return (SWS_EcuM_02953).
 */
FUNC(void, OS_APPL_CODE) ShutdownHook
(
    StatusType Error
)
{
    Console_BootMarkerU32(CONSOLE_TEXT("RECEIVER"), CONSOLE_TEXT("ShutdownHook: OS stopping, status"), (uint32)Error);
    EcuM_Shutdown();
}
#define OS_STOP_SEC_CALLOUT_CODE_SHUTDOWNHOOK
#include "Os_MemMap.h"

/***********************************************************************************************************************
 *  END OF FILE: Os_Callout_Stubs.c
 **********************************************************************************************************************/
