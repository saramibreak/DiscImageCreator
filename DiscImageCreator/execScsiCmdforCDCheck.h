/**
 * Copyright 2011-2026 sarami
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#pragma once

BOOL ReadCDForSearchingOffset(
	PEXEC_TYPE pExecType,
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	PDISC pDisc
);

VOID ReadCDForCheckingByteOrder(
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	CDFLAG::_READ_CD::_ERROR_FLAGS* c2
);

BOOL ReadCDForCheckingReadInOut(
	PEXEC_TYPE pExecType,
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	PDISC pDisc
);

BOOL ReadCDForCheckingSubQ1stIndex(
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	PDISC pDisc
);

BOOL ReadCDForCheckingSubQAdrFirst(
	PEXEC_TYPE pExecType,
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	PDISC pDisc,
	LPBYTE* ppBuf,
	LPBYTE* lpBuf,
	LPBYTE lpCmd,
	LPUINT uiBufLen,
	LPINT nOfs
);

BOOL ReadCDForCheckingSubQAdr(
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	PDISC pDisc,
	PDISC_PER_SECTOR pDiscPerSector,
	LPBYTE lpCmd,
	LPBYTE lpBuf,
	UINT uiBufLen,
	INT nOfs,
	BYTE byIdxOfTrack,
	LPBYTE byMode,
	BYTE bySessionNum,
	FILE* fpCcd
);

BOOL ReadCDForCheckingSecuROM(
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	PDISC pDisc,
	PDISC_PER_SECTOR pDiscPerSector,
	LPBYTE lpCmd
);

BOOL ReadCDForCheckingExe(
	PEXEC_TYPE pExecType,
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	PDISC pDisc,
	LPBYTE pCdb,
	LPBYTE lpBuf
);

BOOL ReadCDCheck(
	PEXEC_TYPE pExecType,
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	PDISC pDisc
);

BOOL ReadGDForCheckingSubQAdr(
	PEXEC_TYPE pExecType,
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	PDISC pDisc,
	PDISC_PER_SECTOR pDiscPerSector
);

// where the cabinet is on the disc; read with the drive, there is no path to it
typedef struct {
	PEXEC_TYPE pExecType;
	PEXT_ARG pExtArg;
	PDEVICE pDevice;
	LPBYTE pCdb;
	LPBYTE lpBuf;
	INT nLBA;
	UINT uiLeft;
} CAB_ON_DISC, *PCAB_ON_DISC;
// the same for InstallShield cabinets, which can be several files
typedef struct {
	CAB_ON_DISC cab; // nLBA and uiLeft: what lpBuf holds
	PDISC pDisc;
} ISC_ON_DISC, *PISC_ON_DISC;

typedef struct {
	FILE* fp; // extracted file, NULL for a cabinet
	INT nIdx;
	long int lPos;
} ISC_FILE, *PISC_FILE;

#ifdef _WIN32
typedef PSP_FILE_CALLBACK MY_PSP_FILE_CALLBACK;
#else
typedef unsigned int (*MY_PSP_FILE_CALLBACK)(
    void* Context,
    unsigned int Notification,
    uintptr_t Param1,
    uintptr_t Param2
    );
int MySetupIterateCabinetA(
	const char* cabinetFile,
	PCAB_ON_DISC pCab,
	MY_PSP_FILE_CALLBACK callback,
	void* context
);
#endif
