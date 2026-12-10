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
 * \file Dcm_Callout_Stubs.c
 * \brief One-shot skeletons of the 16 fixed-name Dcm_Externals.h callouts —
 *        GENERATED ONCE by prte-gen (fixed-name catalogue path, G29),
 *        DEVELOPER-OWNED afterwards (scaffold-first rule).
 *
 * The declarations live in prte_bsw/Dcm/include/Dcm_Externals.h
 * (SWS_BSW_00254); the executable provides the bodies in this
 * <Mod>_Callout_Stubs.c-convention file. Fill
 * them with the project's memory/transfer/file/program-condition
 * integration.
 */

#include "Dcm_Externals.h"

#define DCM_START_SEC_CALLOUT_CODE_READMEMORY
#include "Dcm_MemMap.h"
/**
 * Service 0x23 memory read callout (SWS_Dcm_00539).
 */
FUNC(Dcm_ReturnReadMemoryType, DCM_APPL_CODE) Dcm_ReadMemory
(
    Dcm_OpStatusType OpStatus,
    uint8 MemoryIdentifier,
    uint32 MemoryAddress,
    uint32 MemorySize,
    P2VAR(uint8, AUTOMATIC, DCM_APPL_DATA) MemoryData,
    P2VAR(Dcm_NegativeResponseCodeType, AUTOMATIC, DCM_APPL_DATA) ErrorCode
)
{
    (void)OpStatus;
    (void)MemoryIdentifier;
    (void)MemoryAddress;
    (void)MemorySize;
    (void)MemoryData;
    (void)ErrorCode;
    return DCM_READ_OK;
}
#define DCM_STOP_SEC_CALLOUT_CODE_READMEMORY
#include "Dcm_MemMap.h"

#define DCM_START_SEC_CALLOUT_CODE_WRITEMEMORY
#include "Dcm_MemMap.h"
/**
 * Service 0x3D memory write callout (SWS_Dcm_00540).
 */
FUNC(Dcm_ReturnWriteMemoryType, DCM_APPL_CODE) Dcm_WriteMemory
(
    Dcm_OpStatusType OpStatus,
    uint8 MemoryIdentifier,
    uint32 MemoryAddress,
    uint32 MemorySize,
    P2CONST(uint8, AUTOMATIC, DCM_APPL_DATA) MemoryData,
    P2VAR(Dcm_NegativeResponseCodeType, AUTOMATIC, DCM_APPL_DATA) ErrorCode
)
{
    (void)OpStatus;
    (void)MemoryIdentifier;
    (void)MemoryAddress;
    (void)MemorySize;
    (void)MemoryData;
    (void)ErrorCode;
    return DCM_WRITE_OK;
}
#define DCM_STOP_SEC_CALLOUT_CODE_WRITEMEMORY
#include "Dcm_MemMap.h"

#define DCM_START_SEC_CALLOUT_CODE_PROCESSREQUESTDOWNLOAD
#include "Dcm_MemMap.h"
/**
 * Service 0x34 RequestDownload callout (SWS_Dcm_00756).
 */
FUNC(Std_ReturnType, DCM_APPL_CODE) Dcm_ProcessRequestDownload
(
    Dcm_OpStatusType OpStatus,
    uint8 DataFormatIdentifier,
    uint8 MemoryIdentifier,
    uint32 MemoryAddress,
    uint32 MemorySize,
    P2VAR(uint32, AUTOMATIC, DCM_APPL_DATA) BlockLength,
    P2VAR(Dcm_NegativeResponseCodeType, AUTOMATIC, DCM_APPL_DATA) ErrorCode
)
{
    (void)OpStatus;
    (void)DataFormatIdentifier;
    (void)MemoryIdentifier;
    (void)MemoryAddress;
    (void)MemorySize;
    (void)BlockLength;
    (void)ErrorCode;
    return E_OK;
}
#define DCM_STOP_SEC_CALLOUT_CODE_PROCESSREQUESTDOWNLOAD
#include "Dcm_MemMap.h"

#define DCM_START_SEC_CALLOUT_CODE_PROCESSREQUESTUPLOAD
#include "Dcm_MemMap.h"
/**
 * Service 0x35 RequestUpload callout (SWS_Dcm_00757).
 */
FUNC(Std_ReturnType, DCM_APPL_CODE) Dcm_ProcessRequestUpload
(
    Dcm_OpStatusType OpStatus,
    uint8 DataFormatIdentifier,
    uint8 MemoryIdentifier,
    uint32 MemoryAddress,
    uint32 MemorySize,
    P2VAR(uint32, AUTOMATIC, DCM_APPL_DATA) BlockLength,
    P2VAR(Dcm_NegativeResponseCodeType, AUTOMATIC, DCM_APPL_DATA) ErrorCode
)
{
    (void)OpStatus;
    (void)DataFormatIdentifier;
    (void)MemoryIdentifier;
    (void)MemoryAddress;
    (void)MemorySize;
    (void)BlockLength;
    (void)ErrorCode;
    return E_OK;
}
#define DCM_STOP_SEC_CALLOUT_CODE_PROCESSREQUESTUPLOAD
#include "Dcm_MemMap.h"

#define DCM_START_SEC_CALLOUT_CODE_PROCESSTRANSFERDATAREAD
#include "Dcm_MemMap.h"
/**
 * Service 0x36 upload data callout (SWS_Dcm_00759 shape).
 */
FUNC(Dcm_ReturnReadMemoryType, DCM_APPL_CODE) Dcm_ProcessTransferDataRead
(
    Dcm_OpStatusType OpStatus,
    uint8 MemoryIdentifier,
    uint32 MemoryAddress,
    uint32 MemorySize,
    P2VAR(uint8, AUTOMATIC, DCM_APPL_DATA) MemoryData,
    P2VAR(Dcm_NegativeResponseCodeType, AUTOMATIC, DCM_APPL_DATA) ErrorCode
)
{
    (void)OpStatus;
    (void)MemoryIdentifier;
    (void)MemoryAddress;
    (void)MemorySize;
    (void)MemoryData;
    (void)ErrorCode;
    return DCM_READ_OK;
}
#define DCM_STOP_SEC_CALLOUT_CODE_PROCESSTRANSFERDATAREAD
#include "Dcm_MemMap.h"

#define DCM_START_SEC_CALLOUT_CODE_PROCESSTRANSFERDATAWRITE
#include "Dcm_MemMap.h"
/**
 * Service 0x36 download data callout (SWS_Dcm_00758 shape).
 */
FUNC(Dcm_ReturnWriteMemoryType, DCM_APPL_CODE) Dcm_ProcessTransferDataWrite
(
    Dcm_OpStatusType OpStatus,
    uint8 MemoryIdentifier,
    uint32 MemoryAddress,
    uint32 MemorySize,
    P2CONST(uint8, AUTOMATIC, DCM_APPL_DATA) MemoryData,
    P2VAR(Dcm_NegativeResponseCodeType, AUTOMATIC, DCM_APPL_DATA) ErrorCode
)
{
    (void)OpStatus;
    (void)MemoryIdentifier;
    (void)MemoryAddress;
    (void)MemorySize;
    (void)MemoryData;
    (void)ErrorCode;
    return DCM_WRITE_OK;
}
#define DCM_STOP_SEC_CALLOUT_CODE_PROCESSTRANSFERDATAWRITE
#include "Dcm_MemMap.h"

#define DCM_START_SEC_CALLOUT_CODE_PROCESSREQUESTTRANSFEREXIT
#include "Dcm_MemMap.h"
/**
 * Service 0x37 RequestTransferExit callout (SWS_Dcm_00755 shape).
 */
FUNC(Std_ReturnType, DCM_APPL_CODE) Dcm_ProcessRequestTransferExit
(
    Dcm_OpStatusType OpStatus,
    P2CONST(uint8, AUTOMATIC, DCM_APPL_DATA) transferRequestParameterRecord,
    uint32 transferRequestParameterRecordSize,
    P2VAR(uint8, AUTOMATIC, DCM_APPL_DATA) transferResponseParameterRecord,
    P2VAR(uint32, AUTOMATIC, DCM_APPL_DATA) transferResponseParameterRecordSize,
    P2VAR(Dcm_NegativeResponseCodeType, AUTOMATIC, DCM_APPL_DATA) ErrorCode
)
{
    (void)OpStatus;
    (void)transferRequestParameterRecord;
    (void)transferRequestParameterRecordSize;
    (void)transferResponseParameterRecord;
    (void)transferResponseParameterRecordSize;
    (void)ErrorCode;
    return E_OK;
}
#define DCM_STOP_SEC_CALLOUT_CODE_PROCESSREQUESTTRANSFEREXIT
#include "Dcm_MemMap.h"

#define DCM_START_SEC_CALLOUT_CODE_PROCESSREQUESTADDFILE
#include "Dcm_MemMap.h"
/**
 * Service 0x38 AddFile callout (SWS ch. 8.5 fixed name).
 */
FUNC(Std_ReturnType, DCM_APPL_CODE) Dcm_ProcessRequestAddFile
(
    Dcm_OpStatusType OpStatus,
    uint16 filePathAndNameLength,
    P2CONST(uint8, AUTOMATIC, DCM_APPL_DATA) filePathAndName,
    uint8 dataFormatIdentifier,
    uint64 fileSizeUncompressed,
    uint64 fileSizeCompressed,
    P2VAR(uint64, AUTOMATIC, DCM_APPL_DATA) maxNumberOfBlockLength,
    P2VAR(Dcm_NegativeResponseCodeType, AUTOMATIC, DCM_APPL_DATA) ErrorCode
)
{
    (void)OpStatus;
    (void)filePathAndName;
    (void)filePathAndNameLength;
    (void)dataFormatIdentifier;
    (void)fileSizeUncompressed;
    (void)fileSizeCompressed;
    (void)maxNumberOfBlockLength;
    (void)ErrorCode;
    return E_OK;
}
#define DCM_STOP_SEC_CALLOUT_CODE_PROCESSREQUESTADDFILE
#include "Dcm_MemMap.h"

#define DCM_START_SEC_CALLOUT_CODE_PROCESSREQUESTDELETEFILE
#include "Dcm_MemMap.h"
/**
 * Service 0x38 DeleteFile callout (SWS ch. 8.5 fixed name).
 */
FUNC(Std_ReturnType, DCM_APPL_CODE) Dcm_ProcessRequestDeleteFile
(
    Dcm_OpStatusType OpStatus,
    uint16 filePathAndNameLength,
    P2CONST(uint8, AUTOMATIC, DCM_APPL_DATA) filePathAndName,
    P2VAR(Dcm_NegativeResponseCodeType, AUTOMATIC, DCM_APPL_DATA) ErrorCode
)
{
    (void)OpStatus;
    (void)filePathAndName;
    (void)filePathAndNameLength;
    (void)ErrorCode;
    return E_OK;
}
#define DCM_STOP_SEC_CALLOUT_CODE_PROCESSREQUESTDELETEFILE
#include "Dcm_MemMap.h"

#define DCM_START_SEC_CALLOUT_CODE_PROCESSREQUESTREPLACEFILE
#include "Dcm_MemMap.h"
/**
 * Service 0x38 ReplaceFile callout (SWS ch. 8.5 fixed name).
 */
FUNC(Std_ReturnType, DCM_APPL_CODE) Dcm_ProcessRequestReplaceFile
(
    Dcm_OpStatusType OpStatus,
    uint16 filePathAndNameLength,
    P2CONST(uint8, AUTOMATIC, DCM_APPL_DATA) filePathAndName,
    uint8 dataFormatIdentifier,
    uint64 fileSizeUncompressed,
    uint64 fileSizeCompressed,
    P2VAR(uint64, AUTOMATIC, DCM_APPL_DATA) maxNumberOfBlockLength,
    P2VAR(Dcm_NegativeResponseCodeType, AUTOMATIC, DCM_APPL_DATA) ErrorCode
)
{
    (void)OpStatus;
    (void)filePathAndName;
    (void)filePathAndNameLength;
    (void)dataFormatIdentifier;
    (void)fileSizeUncompressed;
    (void)fileSizeCompressed;
    (void)maxNumberOfBlockLength;
    (void)ErrorCode;
    return E_OK;
}
#define DCM_STOP_SEC_CALLOUT_CODE_PROCESSREQUESTREPLACEFILE
#include "Dcm_MemMap.h"

#define DCM_START_SEC_CALLOUT_CODE_PROCESSREQUESTREADFILE
#include "Dcm_MemMap.h"
/**
 * Service 0x38 ReadFile callout (SWS ch. 8.5 fixed name).
 */
FUNC(Std_ReturnType, DCM_APPL_CODE) Dcm_ProcessRequestReadFile
(
    Dcm_OpStatusType OpStatus,
    uint16 filePathAndNameLength,
    P2CONST(uint8, AUTOMATIC, DCM_APPL_DATA) filePathAndName,
    uint8 dataFormatIdentifier,
    P2VAR(uint64, AUTOMATIC, DCM_APPL_DATA) fileSizeUncompressed,
    P2VAR(uint64, AUTOMATIC, DCM_APPL_DATA) fileSizeCompressed,
    P2VAR(uint64, AUTOMATIC, DCM_APPL_DATA) maxNumberOfBlockLength,
    P2VAR(Dcm_NegativeResponseCodeType, AUTOMATIC, DCM_APPL_DATA) ErrorCode
)
{
    (void)OpStatus;
    (void)filePathAndName;
    (void)filePathAndNameLength;
    (void)dataFormatIdentifier;
    (void)fileSizeUncompressed;
    (void)fileSizeCompressed;
    (void)maxNumberOfBlockLength;
    (void)ErrorCode;
    return E_OK;
}
#define DCM_STOP_SEC_CALLOUT_CODE_PROCESSREQUESTREADFILE
#include "Dcm_MemMap.h"

#define DCM_START_SEC_CALLOUT_CODE_PROCESSREQUESTREADDIR
#include "Dcm_MemMap.h"
/**
 * Service 0x38 ReadDir callout (SWS ch. 8.5 fixed name).
 */
FUNC(Std_ReturnType, DCM_APPL_CODE) Dcm_ProcessRequestReadDir
(
    Dcm_OpStatusType OpStatus,
    uint16 filePathAndNameLength,
    P2CONST(uint8, AUTOMATIC, DCM_APPL_DATA) filePathAndName,
    P2VAR(uint64, AUTOMATIC, DCM_APPL_DATA) dirInfoLength,
    P2VAR(uint64, AUTOMATIC, DCM_APPL_DATA) maxNumberOfBlockLength,
    P2VAR(Dcm_NegativeResponseCodeType, AUTOMATIC, DCM_APPL_DATA) ErrorCode
)
{
    (void)OpStatus;
    (void)filePathAndName;
    (void)filePathAndNameLength;
    (void)dirInfoLength;
    (void)maxNumberOfBlockLength;
    (void)ErrorCode;
    return E_OK;
}
#define DCM_STOP_SEC_CALLOUT_CODE_PROCESSREQUESTREADDIR
#include "Dcm_MemMap.h"

#define DCM_START_SEC_CALLOUT_CODE_WRITEFILE
#include "Dcm_MemMap.h"
/**
 * Service 0x36 file write data callout (SWS ch. 8.5 fixed name).
 */
FUNC(Std_ReturnType, DCM_APPL_CODE) Dcm_WriteFile
(
    Dcm_OpStatusType OpStatus,
    uint64 DataLength,
    P2VAR(uint8, AUTOMATIC, DCM_APPL_DATA) Data,
    P2VAR(Dcm_NegativeResponseCodeType, AUTOMATIC, DCM_APPL_DATA) ErrorCode
)
{
    (void)OpStatus;
    (void)DataLength;
    (void)Data;
    (void)ErrorCode;
    return E_OK;
}
#define DCM_STOP_SEC_CALLOUT_CODE_WRITEFILE
#include "Dcm_MemMap.h"

#define DCM_START_SEC_CALLOUT_CODE_READFILEORDIR
#include "Dcm_MemMap.h"
/**
 * Service 0x36 file/dir read data callout (SWS ch. 8.5 fixed name).
 */
FUNC(Std_ReturnType, DCM_APPL_CODE) Dcm_ReadFileOrDir
(
    Dcm_OpStatusType OpStatus,
    P2VAR(uint64, AUTOMATIC, DCM_APPL_DATA) DataLength,
    P2VAR(uint8, AUTOMATIC, DCM_APPL_DATA) Data,
    P2VAR(Dcm_NegativeResponseCodeType, AUTOMATIC, DCM_APPL_DATA) ErrorCode
)
{
    (void)OpStatus;
    (void)DataLength;
    (void)Data;
    (void)ErrorCode;
    return E_OK;
}
#define DCM_STOP_SEC_CALLOUT_CODE_READFILEORDIR
#include "Dcm_MemMap.h"

#define DCM_START_SEC_CALLOUT_CODE_SETPROGCONDITIONS
#include "Dcm_MemMap.h"
/**
 * Bootloader-jump context store (SWS_Dcm_00543).
 */
FUNC(Std_ReturnType, DCM_APPL_CODE) Dcm_SetProgConditions
(
    Dcm_OpStatusType OpStatus,
    P2CONST(Dcm_ProgConditionsType, AUTOMATIC, DCM_APPL_DATA) ProgConditions
)
{
    (void)OpStatus;
    (void)ProgConditions;
    return E_OK;
}
#define DCM_STOP_SEC_CALLOUT_CODE_SETPROGCONDITIONS
#include "Dcm_MemMap.h"

#define DCM_START_SEC_CALLOUT_CODE_GETPROGCONDITIONS
#include "Dcm_MemMap.h"
/**
 * Bootloader-jump context restore at initialization (SWS_Dcm_00544).
 */
FUNC(Dcm_EcuStartModeType, DCM_APPL_CODE) Dcm_GetProgConditions
(
    P2VAR(Dcm_ProgConditionsType, AUTOMATIC, DCM_APPL_DATA) ProgConditions
)
{
    (void)ProgConditions;
    return DCM_COLD_START;
}
#define DCM_STOP_SEC_CALLOUT_CODE_GETPROGCONDITIONS
#include "Dcm_MemMap.h"

/***********************************************************************************************************************
 *  END OF FILE: Dcm_Callout_Stubs.c
 **********************************************************************************************************************/
