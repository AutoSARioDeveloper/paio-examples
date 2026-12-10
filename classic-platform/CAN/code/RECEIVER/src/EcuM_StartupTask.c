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
 * \file EcuM_StartupTask.c
 * \brief The STARTUP II boot task of this executable (SWS_EcuM_02806).
 *
 * ONE-SHOT generator output: created by prte-gen only when absent,
 * DEVELOPER-OWNED afterwards and never listed in the generated-file list.
 * The task is derived from the configuration: 'OsTask_EcuMStartup' is the one
 * OsTask autostarting in 'OSDEFAULTAPPMODE', the OsAppMode that
 * EcuMDefaultAppMode names (SWS_EcuM_02806 clarification: EcuM_StartupTwo
 * is normally an autostart task of the default application mode). Its body
 * shape follows the BswM configuration of this ECU and must stay paired
 * with it (the BswMRequestProcessing of the BswMEcuMIndication port and the
 * rules conditioned on that port):
 *  - the EcuM indication port is BSWM_DEFERRED (or no rule compares it with
 *    ECUM_STATE_RUN), so the task calls EcuM_StartupTwo only. The STARTUP
 *    indication at the end of EcuM_StartupTwo (SWS_EcuM_04143) is read by the
 *    next BswM_MainFunction (SWS_BswM_00060/00075/00282) and the STARTUP rule
 *    runs the BSW initialization, Rte_Start and, when the ECU wants it, the
 *    RUN transition through a BswMEcuMStateSwitch action (SWS_EcuM_04122).
 *    An EcuM_SetState(ECUM_STATE_RUN) here would overwrite the STARTUP value
 *    before BswM evaluates it, and the RUN mode switch would then reach the
 *    RTE before Rte_Start (RTE_E_UNINIT, SWS_Rte_07682).
 *
 * \trace SWS_EcuM_02806
 */

#include "Os.h"
#include "EcuM.h"
#include "Dlt.h"
#include "PRTE_DltArg.h"

/* "ECUM" / "BOOT": the tuple of the boot line. A BSW caller logs under its
 * module id as the session id (SWS_Dlt_00023); EcuM is module 10. */
#define BOOT_DLT_APP_ID         (0x4543554Du)
#define BOOT_DLT_CONTEXT_ID     (0x424F4F54u)
#define BOOT_DLT_SESSION_ECUM   ((Dlt_SessionIDType)10u)
#define BOOT_DLT_TEXT_MAX       (96u)

/** Sends one boot line on the Log and Trace stream (the Dlt is initialized in
 *  init block I, before the OS starts). No libc: the text is copied by hand. */
static void RECEIVER_BootLog(const char *text)
{
    uint8 payload[BOOT_DLT_TEXT_MAX];
    uint8 argBuffer[BOOT_DLT_TEXT_MAX + PRTE_DLTARG_STRING_OVERHEAD];
    PRTE_DltArgBuilderType args;
    Dlt_MessageLogInfoType logInfo;
    uint16 length = 0u;

    while ((text[length] != '\0') && (length < BOOT_DLT_TEXT_MAX))
    {
        payload[length] = (uint8)text[length];
        length++;
    }

    logInfo.logLevel = DLT_LOG_INFO;
    logInfo.options = 0u;
    logInfo.contextId = BOOT_DLT_CONTEXT_ID;
    logInfo.appId = BOOT_DLT_APP_ID;

    PRTE_DltArg_Begin(&args, argBuffer, (uint16)sizeof(argBuffer));
    (void)PRTE_DltArg_AddString(&args, payload, length);
    logInfo.argCount = args.ArgCount;

    (void)Dlt_SendLogMessage(BOOT_DLT_SESSION_ECUM, &logInfo, argBuffer, args.Length);
}

/**
 * Autostart boot task: STARTUP II. Everything after EcuM_StartupTwo is
 * arbitration- and scheduling-driven; integration steps that belong to the
 * boot (a reset-reason decision, a boot-edge console marker) go here.
 * \trace SWS_EcuM_02806
 */
TASK(OsTask_EcuMStartup)
{
    EcuM_StartupTwo();
    RECEIVER_BootLog("EcuM_StartupTwo done: BswM initializes the communication stack and starts the Rte");
    (void)TerminateTask();
}
/***********************************************************************************************************************
 *  END OF FILE: EcuM_StartupTask.c
 **********************************************************************************************************************/
