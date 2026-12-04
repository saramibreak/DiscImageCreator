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
#include "enum.h"

VOID OutputFsImageDosHeader(
	PIMAGE_DOS_HEADER pIdh
);

VOID OutputFsImageOS2Header(
	PIMAGE_OS2_HEADER pIoh
);

VOID OutputFsImageNtHeader(
	PIMAGE_NT_HEADERS32 pInh
);

VOID OutputFsImageSectionHeader(
	PEXT_ARG pExtArg,
	PDISC pDisc,
	PIMAGE_SECTION_HEADER pIsh,
	LPBOOL bSecurom
);

VOID OutputExportDirectory(
	LPBYTE lpBuf,
	size_t stBufSize,
	UINT uiExportVirtualAddress,
	UINT uiOfs
);

VOID OutputImportDirectory(
	LPBYTE lpBuf,
	size_t stBufSize,
	UINT uiImportVirtualAddress,
	UINT uiOfs
);

VOID OutputResourceDirectory(
	LPBYTE lpBuf,
	size_t stBufSize,
	UINT uiResourceVirtualAddress,
	UINT uiOfs,
	UINT uiOfsToDir,
	LPWCH lpwszFileVer,
	_TCHAR* pTab
);

VOID OutputSecuRomDllDescrambledHeader(
	LPBYTE lpBuf,
	UINT i
);

VOID OutputSecuRomDllHeader(
	LPBYTE lpBuf,
	LPUINT uiOfsOf16,
	LPUINT uiOfsOf32,
	LPUINT uiOfsOfNT,
	LPUINT uiSizeOf16,
	LPUINT uiSizeOf32,
	LPUINT uiSizeOfNT
);

VOID OutputSint16(
	LPBYTE lpBuf,
	UINT uiOfsOf16dll
);

VOID OutputSint32(
	LPBYTE lpBuf,
	UINT uiOfsOf32dll,
	DWORD dwSize,
	BOOL bDummy
);

VOID OutputSintNT(
	LPBYTE lpBuf,
	UINT uiOfsOfNTdll,
	DWORD dwSize,
	BOOL bDummy
);

VOID OutputTocWithPregap(
	PDISC pDisc
);

VOID OutputCDC2Error296(
	LOG_TYPE type,
	LPBYTE lpBuf,
	INT nLBA
);

VOID OutputCDSub96Align(
	LOG_TYPE type,
	LPBYTE lpBuf,
	INT nLBA
);

VOID OutputCDSub96Raw(
	LOG_TYPE type,
	LPBYTE lpBuf,
	INT nLBA
);

VOID OutputCDSubToLog(
	PDISC pDisc,
	PDISC_PER_SECTOR pDiscPerSector,
	LPBYTE lpSubcodeRaw,
	INT nLBA
);
