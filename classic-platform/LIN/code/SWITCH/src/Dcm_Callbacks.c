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
 * \file Dcm_Callbacks.c
 * \brief One-shot Dcm callback skeletons — GENERATED ONCE by prte-gen from
 *        the ECUC FunctionName parameters, DEVELOPER-OWNED afterwards
 *        (scaffold-first rule, example-integrator-code.md par. 1).
 *
 * Fill the bodies with the project's integration logic; keep every body THIN
 * (example-integrator-code.md par. 2). Signatures are SWS-fixed — do not
 * change them. Regeneration never overwrites this file; deleting it and
 * re-running prte-gen re-scaffolds the CURRENT configuration's name set.
 * Names from the project's Dcm ECUC (FunctionName parameters + the
 * ServiceRequestNotification container short-name pairs).
 */

#include "Dcm.h"

/**
 * Data element Xxx_ReadData (SWS_Dcm_00793/91006/91005 per DcmDspDataUsePort).
 */
FUNC(Std_ReturnType, DCM_APPL_CODE) DcmUser_ReadVin
(
    P2VAR(uint8, AUTOMATIC, DCM_APPL_DATA) Data
)
{
    /* The vehicle identification number of SWITCH behind DID 0xF190: the
     * 17 ASCII bytes DcmDspDataByteSize names, copied in transmission order. */
    static const uint8 vin[17] = {
        (uint8)'P', (uint8)'A', (uint8)'I', (uint8)'O', (uint8)'L', (uint8)'I',
        (uint8)'N', (uint8)'S', (uint8)'W', (uint8)'I', (uint8)'T', (uint8)'C',
        (uint8)'H', (uint8)'0', (uint8)'0', (uint8)'0', (uint8)'1'
    };
    uint8 i;

    for (i = 0u; i < 17u; i++)
    {
        Data[i] = vin[i];
    }
    return E_OK;
}

/***********************************************************************************************************************
 *  END OF FILE: Dcm_Callbacks.c
 **********************************************************************************************************************/
