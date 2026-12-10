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
 * \file Det_Callbacks.c
 * \brief One-shot Det callback skeletons — GENERATED ONCE by prte-gen from
 *        the ECUC FunctionName parameters, DEVELOPER-OWNED afterwards
 *        (scaffold-first rule, example-integrator-code.md par. 1).
 *
 * Fill the bodies with the project's integration logic; keep every body THIN
 * (example-integrator-code.md par. 2). Signatures are SWS-fixed — do not
 * change them. Regeneration never overwrites this file; deleting it and
 * re-running prte-gen re-scaffolds the CURRENT configuration's name set.
 * Names from the project's Det ECUC (DetErrorHook / DetReportRuntimeErrorCallout).
 */

#include "Det.h"
#include "Console.h"

/**
 * Development error hook (DetErrorHook, ECUC_Det_00005; SWS_Det_00181).
 *
 * The Det halts the ECU right after its hooks return (SWS_Det_00026), so the
 * Dlt cannot deliver a report any more: the console boot marker carries the
 * identification of the report (module id, instance id, API id, error id).
 */
FUNC(Std_ReturnType, DET_APPL_CODE) RECEIVER_DetErrorHook
(
    uint16 ModuleId,
    uint8 InstanceId,
    uint8 ApiId,
    uint8 ErrorId
)
{
    Console_BootMarkerU32(CONSOLE_TEXT("RECEIVER"), CONSOLE_TEXT("Det development error, module"), (uint32)ModuleId);
    Console_BootMarkerU32(CONSOLE_TEXT("RECEIVER"), CONSOLE_TEXT("Det development error, instance"), (uint32)InstanceId);
    Console_BootMarkerU32(CONSOLE_TEXT("RECEIVER"), CONSOLE_TEXT("Det development error, api"), (uint32)ApiId);
    Console_BootMarkerU32(CONSOLE_TEXT("RECEIVER"), CONSOLE_TEXT("Det development error, error"), (uint32)ErrorId);
    return E_OK;
}

/***********************************************************************************************************************
 *  END OF FILE: Det_Callbacks.c
 **********************************************************************************************************************/
