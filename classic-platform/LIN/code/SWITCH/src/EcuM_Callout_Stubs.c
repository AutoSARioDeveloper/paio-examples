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
 * \file EcuM_Callout_Stubs.c
 * \brief EcuM callout stubs — ECU integration code (SWS ch. 8.5).
 *
 * ONE-SHOT generator output: created by prte-gen only when absent,
 * DEVELOPER-OWNED afterwards and never listed in the generated-file list —
 * the SWS_EcuM_02990 single callout-stubs file of this executable. Fill the
 * empty bodies with the ECU's integration behavior. EcuM_AL_DriverInitZero
 * and EcuM_AL_DriverInitOne start as the default implementation derived from
 * the EcuMDriverInitListZero / EcuMDriverInitListOne module sequences
 * (SWS_EcuM_02905/02907); add the hardware-dependent startup steps of the
 * ECU to them (SWS ch. 7.3.2) and keep them in step with the lists. The
 * EcuM_CheckWakeupHook starts as the query of the driver modules assigned to
 * the wakeup sources by the driver configurations (SWS_EcuM_91006). The
 * configuration instance lives in gen/src/EcuM_Cfg.c (EcuM_Config —
 * returned below, SWS_EcuM_02798).
 *
 * \trace SWS_EcuM_02990
 */

#include "EcuM.h"
#include "EcuM_Externals.h"
/* Public headers of the modules the init blocks initialize (EcuMModuleRef
 * targets: init prototypes and <Mip>_Config instances). */
#include "Det.h"
#include "Mcu.h"
#include "BswM.h"
#include "Dlt.h"
/* The console boot marker, for the windows in which the Dlt cannot carry a
 * message: the non-returning error hook, the switch-off and the reset. */
#include "Console.h"
/* Public headers of the modules EcuM_CheckWakeupHook queries for the wakeup
 * sources assigned to their devices (SWS_EcuM_91006). */
#include "LinIf.h"

/* Generated EcuM configuration instance (gen/src/EcuM_Cfg.c). */
extern CONST(EcuM_ConfigType, ECUM_CONST) EcuM_Config;

#define ECUM_START_SEC_CALLOUT_CODE_ERRORHOOK
#include "EcuM_MemMap.h"
/**
 * Unrecoverable-error hook (called by the EcuM core, SWS ch. 8.5.1).
 * \trace SWS_EcuM_02904
 */
FUNC(void, ECUM_APPL_CODE) EcuM_ErrorHook(uint16 reason)
{
    Console_BootMarkerU32(CONSOLE_TEXT("SWITCH"), CONSOLE_TEXT("EcuM ErrorHook: unrecoverable error, reason"), (uint32)reason);
    for (;;)
    {
        /* unrecoverable - stop */
    }
}
#define ECUM_STOP_SEC_CALLOUT_CODE_ERRORHOOK
#include "EcuM_MemMap.h"

#define ECUM_START_SEC_CALLOUT_CODE_AL_DRIVERINITZERO
#include "EcuM_MemMap.h"
/**
 * Init block 0 (table of SWS_EcuM_02411): the modules that use no post-build
 * configuration, in the order of EcuMDriverInitListZero (ECUC_EcuM_00114,
 * SWS_EcuM_02559); each call derives from EcuMModuleService and
 * EcuMModuleParameter (SWS_EcuM_02730). Low-level startup code of the ECU
 * that has to run before the post-build configuration is determined is
 * added here (SWS ch. 7.3.2).
 * \trace SWS_EcuM_02905
 */
FUNC(void, ECUM_APPL_CODE) EcuM_AL_DriverInitZero(void)
{
    /* 'DetInit': EcuMModuleService 'Init', EcuMModuleParameter POSTBUILD_PTR */
    Det_Init(&Det_Config);
}
#define ECUM_STOP_SEC_CALLOUT_CODE_AL_DRIVERINITZERO
#include "EcuM_MemMap.h"

#define ECUM_START_SEC_CALLOUT_CODE_DETERMINEPBCONFIGURATION
#include "EcuM_MemMap.h"
/**
 * Post-build configuration handoff: return the generated instance.
 * \trace SWS_EcuM_02906
 */
FUNC_P2CONST(EcuM_ConfigType, ECUM_PBCFG, ECUM_APPL_CODE) EcuM_DeterminePbConfiguration(void)
{
    return &EcuM_Config;
}
#define ECUM_STOP_SEC_CALLOUT_CODE_DETERMINEPBCONFIGURATION
#include "EcuM_MemMap.h"

#define ECUM_START_SEC_CALLOUT_CODE_AL_DRIVERINITONE
#include "EcuM_MemMap.h"
/**
 * Init block I (table of SWS_EcuM_02411): pre-OS driver initialization in the
 * order of EcuMDriverInitListOne (ECUC_EcuM_00111, SWS_EcuM_02559); each
 * call derives from EcuMModuleService and EcuMModuleParameter
 * (SWS_EcuM_02730). The hardware-dependent steps Mcu_Init does not cover
 * (clock and PLL bring-up, clock distribution, RAM section initialization)
 * are added here (SWS ch. 7.3.2).
 * \trace SWS_EcuM_02907
 */
FUNC(void, ECUM_APPL_CODE) EcuM_AL_DriverInitOne(void)
{
    /* 'McuInit': EcuMModuleService 'Init', EcuMModuleParameter POSTBUILD_PTR */
    Mcu_Init(&Mcu_Config);
    /* 'BswMPreInit': EcuMModuleService 'Init', EcuMModuleParameter POSTBUILD_PTR */
    BswM_Init(&BswM_Config);
    /* 'DltInit': EcuMModuleService 'Init', EcuMModuleParameter POSTBUILD_PTR */
    Dlt_Init(&Dlt_Config);
}
#define ECUM_STOP_SEC_CALLOUT_CODE_AL_DRIVERINITONE
#include "EcuM_MemMap.h"

#define ECUM_START_SEC_CALLOUT_CODE_ENABLEWAKEUPSOURCES
#include "EcuM_MemMap.h"
/**
 * Enable the wakeup sources of the mask before sleep (SWS ch. 7.5.1).
 * \trace SWS_EcuM_02918
 */
FUNC(void, ECUM_APPL_CODE) EcuM_EnableWakeupSources(EcuM_WakeupSourceType wakeupSource)
{
    (void)wakeupSource;
}
#define ECUM_STOP_SEC_CALLOUT_CODE_ENABLEWAKEUPSOURCES
#include "EcuM_MemMap.h"

#define ECUM_START_SEC_CALLOUT_CODE_GENERATERAMHASH
#include "EcuM_MemMap.h"
/**
 * RAM-integrity hash generation before halt (SWS ch. 7.5.2).
 * \trace SWS_EcuM_02919
 */
FUNC(void, ECUM_APPL_CODE) EcuM_GenerateRamHash(void)
{
}
#define ECUM_STOP_SEC_CALLOUT_CODE_GENERATERAMHASH
#include "EcuM_MemMap.h"

#define ECUM_START_SEC_CALLOUT_CODE_SLEEPACTIVITY
#include "EcuM_MemMap.h"
/**
 * Poll-sequence activity (SWS ch. 7.5.3).
 * \trace SWS_EcuM_02928
 */
FUNC(void, ECUM_APPL_CODE) EcuM_SleepActivity(void)
{
}
#define ECUM_STOP_SEC_CALLOUT_CODE_SLEEPACTIVITY
#include "EcuM_MemMap.h"

#define ECUM_START_SEC_CALLOUT_CODE_CHECKWAKEUPHOOK
#include "EcuM_MemMap.h"
/**
 * Wakeup-source check of the poll sequence (SWS ch. 7.5.3): call the
 * <driver module>_CheckWakeup of the driver module assigned to the given
 * wakeup source (SWS_EcuM_91006 note). The assignment is the wakeup-source
 * reference of the driver configuration; the query functions are
 * CanIf_CheckWakeup (SWS_CANIF_00395), EthIf_CheckWakeup (SWS_EthIf_00244)
 * and Gpt_CheckWakeup (SWS_Gpt_00328).
 * \trace SWS_EcuM_91006
 */
FUNC(void, ECUM_APPL_CODE) EcuM_CheckWakeupHook(EcuM_WakeupSourceType wakeupSource)
{
    /* LIN sources (LinChannelEcuMWakeupSource / LinTrcvWakeupSourceRef): LinIf queries
     * the drivers (SWS_LinIf_00378, SWS_LinIf_00503). */
    if ((wakeupSource & (ECUM_WKSOURCE_WAKEUP_SOURCE_LIN_BODY)) != 0u)
    {
        (void)LinIf_CheckWakeup(wakeupSource);
    }
}
#define ECUM_STOP_SEC_CALLOUT_CODE_CHECKWAKEUPHOOK
#include "EcuM_MemMap.h"

#define ECUM_START_SEC_CALLOUT_CODE_CHECKRAMHASH
#include "EcuM_MemMap.h"
/**
 * RAM-integrity test after the halt returned: 0 = failed, else passed.
 * \trace SWS_EcuM_02921
 */
FUNC(uint8, ECUM_APPL_CODE) EcuM_CheckRamHash(void)
{
    return 1u;
}
#define ECUM_STOP_SEC_CALLOUT_CODE_CHECKRAMHASH
#include "EcuM_MemMap.h"

#define ECUM_START_SEC_CALLOUT_CODE_DISABLEWAKEUPSOURCES
#include "EcuM_MemMap.h"
/**
 * Disable the wakeup sources of the mask (SWS ch. 7.5.4).
 * \trace SWS_EcuM_02922
 */
FUNC(void, ECUM_APPL_CODE) EcuM_DisableWakeupSources(EcuM_WakeupSourceType wakeupSource)
{
    (void)wakeupSource;
}
#define ECUM_STOP_SEC_CALLOUT_CODE_DISABLEWAKEUPSOURCES
#include "EcuM_MemMap.h"

#define ECUM_START_SEC_CALLOUT_CODE_AL_DRIVERRESTART
#include "EcuM_MemMap.h"
/**
 * WakeupRestart driver re-init (SWS ch. 7.5.5): restart the drivers of the
 * EcuMDriverRestartList (SWS_EcuM_02947/02561/02562) so they detect the
 * wakeup cause and report it via EcuM_SetWakeupEvent.
 * \trace SWS_EcuM_02923
 */
FUNC(void, ECUM_APPL_CODE) EcuM_AL_DriverRestart(void)
{
}
#define ECUM_STOP_SEC_CALLOUT_CODE_AL_DRIVERRESTART
#include "EcuM_MemMap.h"

#define ECUM_START_SEC_CALLOUT_CODE_STARTWAKEUPSOURCES
#include "EcuM_MemMap.h"
/**
 * Start the wakeup sources for validation (SWS ch. 7.5.6).
 * \trace SWS_EcuM_02924
 */
FUNC(void, ECUM_APPL_CODE) EcuM_StartWakeupSources(EcuM_WakeupSourceType wakeupSource)
{
    (void)wakeupSource;
}
#define ECUM_STOP_SEC_CALLOUT_CODE_STARTWAKEUPSOURCES
#include "EcuM_MemMap.h"

#define ECUM_START_SEC_CALLOUT_CODE_CHECKVALIDATION
#include "EcuM_MemMap.h"
/**
 * Validation poll: report a genuine wakeup via EcuM_ValidateWakeupEvent
 * (SWS ch. 8.5.5.2).
 * \trace SWS_EcuM_02925
 */
FUNC(void, ECUM_APPL_CODE) EcuM_CheckValidation(EcuM_WakeupSourceType wakeupSource)
{
    (void)wakeupSource;
}
#define ECUM_STOP_SEC_CALLOUT_CODE_CHECKVALIDATION
#include "EcuM_MemMap.h"

#define ECUM_START_SEC_CALLOUT_CODE_STOPWAKEUPSOURCES
#include "EcuM_MemMap.h"
/**
 * Stop the wakeup sources after validation failure (SWS ch. 7.5.6).
 * \trace SWS_EcuM_02926
 */
FUNC(void, ECUM_APPL_CODE) EcuM_StopWakeupSources(EcuM_WakeupSourceType wakeupSource)
{
    (void)wakeupSource;
}
#define ECUM_STOP_SEC_CALLOUT_CODE_STOPWAKEUPSOURCES
#include "EcuM_MemMap.h"

#define ECUM_START_SEC_CALLOUT_CODE_ONGOOFFONE
#include "EcuM_MemMap.h"
/**
 * Entering OffPreOS (SWS ch. 7.4.1).
 * \trace SWS_EcuM_02916
 */
FUNC(void, ECUM_APPL_CODE) EcuM_OnGoOffOne(void)
{
}
#define ECUM_STOP_SEC_CALLOUT_CODE_ONGOOFFONE
#include "EcuM_MemMap.h"

#define ECUM_START_SEC_CALLOUT_CODE_ONGOOFFTWO
#include "EcuM_MemMap.h"
/**
 * Entering OffPostOS (SWS ch. 7.4.2).
 * \trace SWS_EcuM_02917
 */
FUNC(void, ECUM_APPL_CODE) EcuM_OnGoOffTwo(void)
{
}
#define ECUM_STOP_SEC_CALLOUT_CODE_ONGOOFFTWO
#include "EcuM_MemMap.h"

#define ECUM_START_SEC_CALLOUT_CODE_AL_SWITCHOFF
#include "EcuM_MemMap.h"
/**
 * Switch the ECU off (SWS ch. 7.4.2) - must not return.
 * \trace SWS_EcuM_02920
 */
FUNC(void, ECUM_APPL_CODE) EcuM_AL_SwitchOff(void)
{
    Console_BootMarker(CONSOLE_TEXT("SWITCH"), CONSOLE_TEXT("EcuM AL_SwitchOff: ECU off, stop the process to power it again"));
    for (;;)
    {
        /* ECU off - parked */
    }
}
#define ECUM_STOP_SEC_CALLOUT_CODE_AL_SWITCHOFF
#include "EcuM_MemMap.h"

#define ECUM_START_SEC_CALLOUT_CODE_AL_RESET
#include "EcuM_MemMap.h"
/**
 * Perform the reset of the given kind (SWS ch. 7.4.2).
 * \trace SWS_EcuM_04065
 */
FUNC(void, ECUM_APPL_CODE) EcuM_AL_Reset(EcuM_ResetType reset)
{
    Console_BootMarkerU32(CONSOLE_TEXT("SWITCH"), CONSOLE_TEXT("EcuM AL_Reset: reset requested, kind"), (uint32)reset);
}
#define ECUM_STOP_SEC_CALLOUT_CODE_AL_RESET
#include "EcuM_MemMap.h"

/***********************************************************************************************************************
 *  END OF FILE: EcuM_Callout_Stubs.c
 **********************************************************************************************************************/
