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
#include "struct.h"
#include "check.h"
#include "convert.h"
#include "get.h"
#include "output.h"

BOOL GetAlignedCallocatedBuffer(
	PDEVICE pDevice,
	LPBYTE* ppSrcBuf,
	UINT uiSize,
	LPBYTE* ppOutBuf,
	LPCTSTR pszFuncName,
	LONG lLineNum
) {
	*ppSrcBuf = (LPBYTE)calloc(uiSize + pDevice->AlignmentMask, sizeof(BYTE));
	if (!*ppSrcBuf) {
		OutputLastErrorNumAndString(pszFuncName, lLineNum);
		return FALSE;
	}
	*ppOutBuf = (LPBYTE)ConvParagraphBoundary(pDevice, *ppSrcBuf);
	return TRUE;
}

BOOL GetHandle(
	PDEVICE pDevice
) {
#if defined(_WIN32)
	CONST size_t bufSize = 8;
	_TCHAR szBuf[bufSize] = {};
	_sntprintf(szBuf, bufSize, _T("\\\\.\\%c:"), pDevice->byDriveLetter);
	szBuf[7] = 0;
	pDevice->hDevice = CreateFile(szBuf, GENERIC_READ | GENERIC_WRITE,
		FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
	if (pDevice->hDevice == INVALID_HANDLE_VALUE) {
#elif defined(__linux__)
	pDevice->hDevice = open(pDevice->drivepath, O_RDWR | O_EXCL | O_NONBLOCK, 0777);
	if (pDevice->hDevice == -1) {
		// Write-protected / read-only media (e.g. a write-protected floppy)
		// rejects O_RDWR with EROFS. Dumping only needs read access, so fall
		// back to read-only; setDiscSpeed (which needs write) is then skipped.
		pDevice->hDevice = open(pDevice->drivepath, O_RDONLY | O_EXCL | O_NONBLOCK, 0777);
	}
	if (pDevice->hDevice == -1) {
#elif defined(__APPLE__) && defined(__MACH__)
	pDevice->hDevice = GetSCSITaskInterface(pDevice->drivepath);
	if (pDevice->hDevice == NULL) {
#endif
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	return TRUE;
}

BOOL GetDriveOffsetManually(
	LPINT lpDriveOffset
) {
	_TCHAR aBuf[6 + 1] = {};
	OutputString(
		"This drive doesn't define in driveOffset.txt\n"
		"Please input drive offset(Samples): ");
	if (!_tscanf(_T("%6[^\n]%*[^\n]"), aBuf)) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	if (_gettchar() == EOF) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	*lpDriveOffset = _ttoi(aBuf);
	return TRUE;
}

static FILE* GetAppUsedFilePointer(
	LPCTSTR filename,
	size_t filelen
) {
	FILE* fp = NULL;
#ifdef _WIN32
	UNREFERENCED_PARAMETER(filelen);
	fp = OpenProgrammabledFile(filename, _T("r"));
#else
	char pathLocalShare[128] = { "/usr/local/share/DiscImageCreator/" };
	if (strlen(pathLocalShare) + filelen + 1 > 128) {
		return NULL;
	}
	strncat(pathLocalShare, filename, filelen);
	if (PathFileExists(pathLocalShare)) {
		fp = fopen(pathLocalShare, "r");
	}
	else {
		char pathShare[128] = { "/usr/share/DiscImageCreator/" };
		if (strlen(pathShare) + filelen + 1 > 128) {
			return NULL;
		}
		strncat(pathShare, filename, filelen);
		if (PathFileExists(pathShare)) {
			fp = fopen(pathShare, "r");
		}
		else {
			fp = OpenProgrammabledFile(filename, _T("r"));
		}
	}
#endif
	return fp;
}

static VOID RemoveMultipleOrLastSpace(
	LPCSTR pszSrc,
	LPSTR pszDst,
	size_t size
) {
	for (size_t src = 0, dst = 0; src < size; src++) {
		if (pszSrc[src] == ' ' &&
			(src == size - 1 || pszSrc[src + 1] == ' ' || pszSrc[src + 1] == '\0')) {
			continue;
		}
		pszDst[dst++] = pszSrc[src];
	}
}

BOOL GetDriveOffsetAuto(
	PDEVICE pDevice,
	LPINT lpDriveOffset
) {
	CONST _TCHAR* fname = _T("driveOffset.txt");
	FILE* fpDrive = GetAppUsedFilePointer(fname, _tcslen(fname));
	if (!fpDrive) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}

	CHAR szTmpVendor[DRIVE_VENDOR_ID_SIZE + 1] = {};
	// Each name in the list is "vendor - product"
	CHAR szTmpProduct[2 + DRIVE_PRODUCT_ID_SIZE + 1] = "- ";
	RemoveMultipleOrLastSpace(pDevice->szVendorId, szTmpVendor, DRIVE_VENDOR_ID_SIZE);
	RemoveMultipleOrLastSpace(pDevice->szProductId, &szTmpProduct[2], DRIVE_PRODUCT_ID_SIZE);
	CONST size_t vendorLen = strlen(szTmpVendor);
	CONST size_t productLen = strlen(szTmpProduct);

	// 0: not found, 1: name contains the product, 2: same product, 3: same vendor and product
	INT nMatch = 0;
	LPCH pTrimBuf[4] = {};
	CHAR lpBuf[1024] = {};

	while (nMatch < 3 && fgets(lpBuf, sizeof(lpBuf), fpDrive)) {
		pTrimBuf[0] = strtok(lpBuf, "	"); // tab
		for (INT nRoop = 1; nRoop < 4; nRoop++) {
			pTrimBuf[nRoop] = strtok(NULL, "	"); // tab
		}
		if (pTrimBuf[0] == NULL || pTrimBuf[1] == NULL || pTrimBuf[2] == NULL || *pTrimBuf[0] == '\n') {
			continue;
		}
		INT nTmpMatch = 0;
		CONST size_t nameLen = strlen(pTrimBuf[0]);
		if (nameLen >= productLen && strcmp(pTrimBuf[0] + nameLen - productLen, szTmpProduct) == 0) {
			nTmpMatch = strncmp(pTrimBuf[0], szTmpVendor, vendorLen) == 0 ? 3 : 2;
		}
		else if (strstr(pTrimBuf[0], &szTmpProduct[2]) != NULL) {
			nTmpMatch = 1;
		}
		if (nTmpMatch > nMatch) {
			nMatch = nTmpMatch;
			*lpDriveOffset = atoi(pTrimBuf[1]);
		}
	}
	fclose(fpDrive);
	return nMatch > 0;
}

// https://hima-tubusi.blogspot.com/2014/09/strtok.html
static char* strtoks(char* s1, const char* s2) {
	static char* str = 0;
	size_t i, j;

	if (s1) {
		str = s1;
	}
	else {
		s1 = str;
	}
	if (!s1) { return(0); }

	j = strlen(s2);

	while (1) {
		if (!*str) {
			str = 0;
			return(s1);
		}

		for (i = 0; i < j; i++) {
			if (*str == s2[i]) {
				*str++ = 0;
				return(s1);
			}
		}

		str++;
	}
}

BOOL GetReadBufParamAndSize(
	PDEVICE pDevice,
	LPBYTE lpCommand,
	LPUINT lpuiBufSize,
	LPBOOL lpScrambled
) {
	BOOL bGet = FALSE;
	CONST _TCHAR* fname = _T("DVDRawBruteforce - Drive Sheet - Sheet1.tsv");
	FILE* fp = GetAppUsedFilePointer(fname, _tcslen(fname));
	if (!fp) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}

	CHAR szTmpProduct[DRIVE_PRODUCT_ID_SIZE + 1] = {};
	memcpy(szTmpProduct, pDevice->szProductId, DRIVE_PRODUCT_ID_SIZE);

	CHAR szTmpProduct2[DRIVE_PRODUCT_ID_SIZE + 1] = {};
	LPCH pTrimProduct[3] = {};
	
	pTrimProduct[0] = strtok(szTmpProduct, " "); // space
	for (INT nRoop = 1; nRoop < 3; nRoop++) {
		pTrimProduct[nRoop] = strtok(NULL, " "); // space
	}
	for (INT nRoop = 2; 0 < nRoop; nRoop--) {
		if (pTrimProduct[nRoop] != NULL) {
			memcpy(szTmpProduct2, pTrimProduct[nRoop], strlen(pTrimProduct[nRoop]));
			break;
		}
	}

	LPCH pTrimBuf[12] = {};
	CHAR lpBuf[1024] = {};
	LPCH pTrimCommand[3] = {};

	while ((fgets(lpBuf, sizeof(lpBuf), fp))) {
		pTrimBuf[0] = strtoks(lpBuf, "	"); // tab
		for (INT nRoop = 1; nRoop < 12; nRoop++) {
			pTrimBuf[nRoop] = strtoks(NULL, "	"); // tab
		}
		if (strstr(pTrimBuf[1], szTmpProduct2) != NULL) {
			CHAR* tmpCmd = pTrimBuf[4];
			if (!strncmp(tmpCmd, "No", 2)) {
				OutputErrorString("[ERROR] This drive [%.16" CHARWIDTH "s] doesn't support DVD raw dumping\n", pDevice->szProductId);
				return FALSE;
			}
			pTrimCommand[0] = strtok(tmpCmd, " "); // space
			lpCommand[0] = (BYTE)strtoul(pTrimCommand[0], NULL, 16);
			for (INT nRoop = 1; nRoop < 3; nRoop++) {
				pTrimCommand[nRoop] = strtok(NULL, " "); // space
				lpCommand[nRoop] = (BYTE)strtoul(pTrimCommand[nRoop], NULL, 16);
			}
			*lpuiBufSize = (UINT)atoi(pTrimBuf[5]);
			if (!strncmp(pTrimBuf[6], "Yes", 3)) {
				*lpScrambled = TRUE;
			}
			bGet = TRUE;
			break;
		}
	}
	fclose(fp);

	if (!bGet) {
		OutputErrorString("[ERROR] This drive [%.16" CHARWIDTH "s] isn't defined in [%s]\n", pDevice->szProductId, fname);
	}
	return bGet;
}

BOOL GetReadErrorFileName(
	PEXT_ARG pExtArg,
	CHAR protectFname[MAX_FNAME_FOR_VOLUME]
) {
	size_t size1 = strlen(protectFname);
	for (INT i = 0; i < MAX_READ_ERROR_FILE_COUNT; i++) {
		// -1 is to skip the null character
		size_t size2 = strlen(pExtArg->FILE.readError[i]) - 1;
		if (size1 == size2 &&
			!strncmp(protectFname, pExtArg->FILE.readError[i], size2)) {
			return TRUE;
		}
	}
	return FALSE;
}

INT GetReadErrorFileIdx(
	PEXT_ARG pExtArg,
	PDISC pDisc,
	INT nLBA
) {
	INT idx = 0;
	if (pDisc->PROTECT.byExist == physicalErr) {
		for (INT i = 0; i < pExtArg->FILE.readErrCnt; i++) {
			if (pDisc->PROTECT.ERROR_SECTOR.nExtentPos[i] <= nLBA &&
				nLBA <= pDisc->PROTECT.ERROR_SECTOR.nExtentPos[i] + pDisc->PROTECT.ERROR_SECTOR.nSectorSize[i]) {
				idx = i;
				break;
			}
		}
	}
	return idx;
}

BOOL GetFilenameToSkipError(
	CHAR szFilename[][MAX_FNAME_FOR_VOLUME]
) {
	FILE* fp = GetAppUsedFilePointer(_T("ReadErrorProtect.txt"), _tcslen(_T("ReadErrorProtect.txt")));
	if (!fp) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		OutputErrorString(" => ReadErrorProtect.txt");
		return FALSE;
	}
	CHAR comment[MAX_FNAME_FOR_VOLUME] = {};
	if (fgets(comment, MAX_FNAME_FOR_VOLUME, fp)) {
		// 2nd, 3rd ... line is filename
		for (INT i = 0; i < MAX_READ_ERROR_FILE_COUNT; i++) {
			if (!fgets(szFilename[i], MAX_FNAME_FOR_VOLUME, fp)) {
				break;
			}
		}
	}
	else {
		return FALSE;
	}
	return TRUE;
}

BOOL GetC2ErrorFileName(
	PEXT_ARG pExtArg,
	CHAR protectFname[MAX_FNAME_FOR_VOLUME]
) {
	size_t size1 = strlen(protectFname);
	for (INT i = 0; i < MAX_READ_ERROR_FILE_COUNT; i++) {
		// -1 is to skip the null character
		size_t size2 = strlen(pExtArg->FILE.c2Error[i]) - 1;
		if (size1 == size2 &&
			!strncmp(protectFname, pExtArg->FILE.c2Error[i], size2)) {
			return TRUE;
		}
	}
	return FALSE;
}

INT GetC2ErrorFileIdx(
	PEXT_ARG pExtArg,
	PDISC pDisc,
	INT nLBA
) {
	INT idx = 0;
	if (pDisc->PROTECT.byExist == c2Err) {
		while (idx < pExtArg->FILE.c2ErrCnt) {
			if (pDisc->PROTECT.ERROR_SECTOR.nExtentPos[idx] <= nLBA &&
				nLBA <= pDisc->PROTECT.ERROR_SECTOR.nExtentPos[idx] + pDisc->PROTECT.ERROR_SECTOR.nSectorSize[idx]) {
				return idx;
			}
			idx++;
		}
	}
	return idx;
}

BOOL GetFilenameToFixError(
	CHAR szFilename[][MAX_FNAME_FOR_VOLUME]
) {
	FILE* fp = GetAppUsedFilePointer(_T("C2ErrorProtect.txt"), _tcslen(_T("C2ErrorProtect.txt")));
	if (!fp) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	CHAR comment[MAX_FNAME_FOR_VOLUME] = {};
	if (fgets(comment, MAX_FNAME_FOR_VOLUME, fp)) {
		// 2nd, 3rd ... line is filename
		for (INT i = 0; i < MAX_READ_ERROR_FILE_COUNT; i++) {
			if (!fgets(szFilename[i], MAX_FNAME_FOR_VOLUME, fp)) {
				break;
			}
		}
	}
	else {
		return FALSE;
	}
	return TRUE;
}

BOOL GetTimeStamp(
	_TCHAR* pszTime,
	size_t stBufsize,
	DWORD dwTime
) {
	time_t timeDateStamp = (time_t)dwTime;
	tm* ctime = gmtime(&timeDateStamp);
	if (!ctime) {
		return FALSE;
	}
	_tcsftime(pszTime, stBufsize / sizeof(_TCHAR), _T("%FT%T"), ctime);
	return TRUE;
}

UINT64 GetFileSize64(
	INT64 n64Offset,
	FILE* fp
) {
	if (!fp || n64Offset < 0) {
		return 0;
	}
	if (_fseeki64(fp, 0, SEEK_END) != 0) {
		return 0;
	}

	INT64 n64FileSize = _ftelli64(fp);

	if (_fseeki64(fp, n64Offset, SEEK_SET) != 0) {
		return 0;
	}
	if (n64FileSize < 0) {
		return 0;
	}
	return (UINT64)n64FileSize;
}

UINT GetFileSize(
	INT nOffset,
	FILE* fp
) {
	UINT64 ui64FileSize = GetFileSize64(nOffset, fp);

	if (ui64FileSize > UINT_MAX) {
		return 0;
	}
	return (UINT)ui64FileSize;
}

BOOL GetDiscSize(
	LPTSTR path,
	PUINT64 lpSize
) {
	BOOL bRet = TRUE;
#ifdef _WIN32
	WIN32_FIND_DATA FindData;
	HANDLE hFind = FindFirstFile(path, &FindData);
	size_t len = _tcslen(path) - 1;
	path[len] = 0;
	if (hFind != INVALID_HANDLE_VALUE) {
		do {
			UINT64 size = 0;
			if (FindData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
				if (!_tcscmp(_T("."), FindData.cFileName) || !_tcscmp(_T(".."), FindData.cFileName)) {
					continue;
				}
				_TCHAR buf[MAX_PATH] = {};
				_stprintf(buf, _T("%s%s\\*"), path, FindData.cFileName);
				if (GetDiscSize(buf, &size) == FALSE) {
					bRet = FALSE;
					break;
				}
				*lpSize += size;
			}
			else {
				*lpSize += MAKEDWORD64(FindData.nFileSizeLow, FindData.nFileSizeHigh);
			}
		} while (FindNextFile(hFind, &FindData));
	}
	else {
		bRet = FALSE;
	}
	FindClose(hFind);
#else
	// TODO
	UNREFERENCED_PARAMETER(path);
	UNREFERENCED_PARAMETER(lpSize);
#endif
	return bRet;
}

WORD GetSizeOrWordForVolDesc(
	LPBYTE lpBuf
) {
	WORD val = MAKEWORD(lpBuf[0], lpBuf[1]);
	if (val == 0) {
		val = MAKEWORD(lpBuf[3], lpBuf[2]);
	}
	return val;
}

UINT GetSizeOrUintForVolDesc(
	LPBYTE lpBuf,
	UINT uiMax
) {
	UINT val = MAKEUINT(MAKEWORD(lpBuf[0], lpBuf[1]),
		MAKEWORD(lpBuf[2], lpBuf[3]));
	if (val == 0 || val >= uiMax) {
		val = MAKEUINT(MAKEWORD(lpBuf[7], lpBuf[6]),
			MAKEWORD(lpBuf[5], lpBuf[4]));
	}
	return val;
}

BYTE GetMode(
	PDISC_PER_SECTOR pDiscPerSector,
	INT nType
) {
	BYTE byMode = 0;
	if ((pDiscPerSector->subch.current.byCtl & AUDIO_DATA_TRACK) == AUDIO_DATA_TRACK) {
		if (IsValidMainDataHeader(pDiscPerSector->mainHeader.current)) {
			if ((pDiscPerSector->mainHeader.current[15] & 0x60) == 0x60 && nType == unscrambled) {
				byMode = BcdToDec((BYTE)(pDiscPerSector->mainHeader.current[15] ^ 0x60));
			}
			else {
				byMode = pDiscPerSector->mainHeader.current[15];
			}
		}
		else {
			if ((pDiscPerSector->mainHeader.prev[15] & 0x60) == 0x60 && nType == unscrambled) {
				byMode = BcdToDec(pDiscPerSector->mainHeader.prev[15]);
			}
			else {
				byMode = pDiscPerSector->mainHeader.prev[15];
			}
		}
	}
	else if ((pDiscPerSector->subch.current.byCtl & AUDIO_DATA_TRACK) == 0) {
		byMode = DATA_BLOCK_MODE0;
	}
	else {
		if ((pDiscPerSector->mainHeader.prev[15] & 0x60) == 0x60 && nType == unscrambled) {
			byMode = BcdToDec(pDiscPerSector->mainHeader.prev[15]);
		}
		else {
			byMode = pDiscPerSector->mainHeader.prev[15];
		}
	}
	return byMode;
}

BOOL GetWriteOffset(
	PDISC pDisc,
	LPBYTE lpBuf,
	INT nSectorNum,
	INT nLBA
) {
	BOOL bRet = FALSE;
	for (INT i = 0; i < CD_RAW_SECTOR_SIZE * nSectorNum; i++) {
		if (IsValidMainDataHeader(lpBuf + i)) {
			BYTE sm = BcdToDec((BYTE)(lpBuf[i + 12] ^ 0x01));
			BYTE ss = BcdToDec((BYTE)(lpBuf[i + 13] ^ 0x80));
			BYTE sf = BcdToDec((BYTE)(lpBuf[i + 14]));
			if ((sm & 0x01) == 1 && (ss & 0x50) == 80) {
				break;
			}
			INT tmpLBA = MSFtoLBA(sm, ss, sf) - 150;
			pDisc->MAIN.nCombinedOffset = CD_RAW_SECTOR_SIZE * -(tmpLBA - nLBA) + i;
			bRet = TRUE;
			break;
		}
	}
	return bRet;
}

BOOL GetCmd(
	LPTSTR szPath,
	LPCTSTR szFname,
	LPCTSTR szExt
) {
	if (!::GetModuleFileName(NULL, szPath, _MAX_PATH)) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	_TCHAR szDrive[_MAX_DRIVE] = {};
	_TCHAR szDir[_MAX_DIR] = {};
	_tsplitpath(szPath, szDrive, szDir, NULL, NULL);
	_tmakepath(szPath, szDrive, szDir, szFname, szExt);
	return TRUE;
}

BOOL GetEccEdcCmd(
	LPTSTR pszStr,
	size_t cmdSize,
	LPCTSTR pszCmd,
	LPCTSTR pszType,
	LPCTSTR pszImgPath,
	INT nStartLBA,
	INT nEndLBA
) {
	_TCHAR szPathForEcc[_MAX_PATH] = {};
#ifdef _WIN32
	BOOL bRet = GetCmd(szPathForEcc, _T("EccEdc"), _T("exe"));
#else
	BOOL bRet = GetCmd(szPathForEcc, _T("./EccEdc"), _T(".out"));
#endif
	if (bRet && PathFileExists(szPathForEcc)) {
		if (!_tcscmp(pszCmd, _T("check"))) {
#ifdef _WIN32
			_sntprintf(pszStr, cmdSize,
				_T("\"\"%s\" %s %s \"%s\"\""), szPathForEcc, pszCmd, pszType, pszImgPath);
#else
			_sntprintf(pszStr, cmdSize,
				_T("\"%s\" %s %s \"%s\""), szPathForEcc, pszCmd, pszType, pszImgPath);
#endif
		}
		else if (!_tcscmp(pszCmd, _T("fix"))) {
#ifdef _WIN32
			_sntprintf(pszStr, cmdSize,
				_T("\"\"%s\" %s %s \"%s\"\" %d %d"),
				szPathForEcc, pszCmd, pszType, pszImgPath, nStartLBA, nEndLBA);
#else
			_sntprintf(pszStr, cmdSize,
				_T("\"%s\" %s %s \"%s\" %d %d"),
				szPathForEcc, pszCmd, pszType, pszImgPath, nStartLBA, nEndLBA);
#endif
		}
	}
	else {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		OutputErrorString(" => %s\n", szPathForEcc);
		bRet = FALSE;
	}
	return bRet;
}

BOOL GetUnscCmd(
	LPTSTR pszStr,
	size_t cmdSize,
	LPCTSTR pszPath,
	INT nType
) {
	_TCHAR szDrive[_MAX_DRIVE] = {};
	_TCHAR szDir[_MAX_DIR] = {};
	_TCHAR szFname[_MAX_FNAME] = {};
	_TCHAR szPathForIso[_MAX_PATH] = {};
	_TCHAR szPathForLog[_MAX_PATH] = {};

	_tsplitpath(pszPath, szDrive, szDir, szFname, NULL);
	_tmakepath(szPathForIso, szDrive, szDir, szFname, _T(".iso"));
	_tmakepath(szPathForLog, szDrive, szDir, szFname, _T(".txt"));

	_TCHAR szPathForUnsc[_MAX_PATH] = {};
#ifdef _WIN32
	BOOL bRet = GetCmd(szPathForUnsc, _T("unscrambler"), _T("exe"));
#else
	BOOL bRet = GetCmd(szPathForUnsc, _T("./unscrambler"), _T(".out"));
#endif
	if (bRet && PathFileExists(szPathForUnsc)) {
#ifdef _WIN32
		INT ret = _sntprintf(pszStr, cmdSize,
			_T("\"\"%s\" \"%s\" \"%s\" %d > \"%s\" 2>&1\""),
			szPathForUnsc, pszPath, szPathForIso, nType, szPathForLog);
#else
		INT ret = _sntprintf(pszStr, cmdSize,
			_T("\"%s\" \"%s\" \"%s\" %d > \"%s\" 2>&1"),
			szPathForUnsc, pszPath, szPathForIso, nType, szPathForLog);
#endif
		if (ret < 0 || (size_t)ret >= cmdSize) {
			OutputErrorString("Command line too long\n");
			return FALSE;
		}
	}
	else {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		OutputErrorString(" => %s\n", szPathForUnsc);
		bRet = FALSE;
	}
	return bRet;
}

BOOL GetDVDProtectionCmd(
	PDEVICE pDevice,
	LPTSTR pszStr,
	size_t cmdSize,
	_PROTECT_TYPE_DVD protect,
	LPCTSTR pszPath
) {
	_TCHAR szDrive[_MAX_DRIVE] = {};
	_TCHAR szDir[_MAX_DIR] = {};
	_TCHAR szFname[_MAX_FNAME] = {};
	_TCHAR szPathForKey[_MAX_PATH] = {};
	_tsplitpath(pszPath, szDrive, szDir, szFname, NULL);

	_TCHAR keyPath[_MAX_FNAME] = {};
	_TCHAR keyFile[10] = {}; 
	if (protect == css) {
		_tcsncpy(keyFile, _T("_CSSKey"), 8);
	}
	else if (protect == cppm) {
		_tcsncpy(keyFile, _T("_CPPMKey"), 9);
	}
	else if (protect == cprm) {
		_tcsncpy(keyFile, _T("_CPRMKey"), 9);
	}

	if (_tcslen(szFname) + _tcslen(keyFile) > _MAX_FNAME) {
		OutputErrorString("Path too long\n");
		return FALSE;
	}
	_tcsncpy(keyPath, szFname, SIZE_OF_ARRAY(keyPath));
	_tcsncat(keyPath, keyFile, SIZE_OF_ARRAY(keyPath) - _tcslen(keyPath) - 1);

	_TCHAR szPathForCss[_MAX_PATH] = {};
#ifdef _WIN32
	_tmakepath(szPathForKey, szDrive, szDir, keyPath, _T("txt"));
	BOOL bRet = GetCmd(szPathForCss, _T("DVDAuth"), _T("exe"));
#else
	_tmakepath(szPathForKey, szDrive, szDir, keyPath, _T(".txt"));
	BOOL bRet = GetCmd(szPathForCss, _T("./DVDAuth"), _T(".out"));
#endif
	if (bRet && PathFileExists(szPathForCss)) {
		INT ret = -1;
#ifdef _WIN32
		if (protect == css) {
			ret = _sntprintf(pszStr, cmdSize,
				_T("\"\"%s\" %c css \"%s\"\""), szPathForCss, pDevice->byDriveLetter, szPathForKey);
		}
		else if (protect == cppm) {
			ret = _sntprintf(pszStr, cmdSize,
				_T("\"\"%s\" %c cppm \"%s\"\""), szPathForCss, pDevice->byDriveLetter, szPathForKey);
}
		else if (protect == cprm) {
			ret = _sntprintf(pszStr, cmdSize,
				_T("\"\"%s\" %c cprm \"%s\"\""), szPathForCss, pDevice->byDriveLetter, szPathForKey);
		}
#else
		if (protect == css) {
			ret = _sntprintf(pszStr, cmdSize,
				_T("\"%s\" %s css \"%s\""), szPathForCss, pDevice->drivepath, szPathForKey);
		}
		else if (protect == cppm) {
			ret = _sntprintf(pszStr, cmdSize,
				_T("\"%s\" %s cppm \"%s\""), szPathForCss, pDevice->drivepath, szPathForKey);
		}
		else if (protect == cprm) {
			ret = _sntprintf(pszStr, cmdSize,
				_T("\"%s\" %s cprm \"%s\""), szPathForCss, pDevice->drivepath, szPathForKey);
		}
#endif
		if (ret < 0 || (size_t)ret >= cmdSize) {
			OutputErrorString("Failed to create command line\n");
			return FALSE;
		}
		OutputString("%s\n", pszStr);
	}
	else {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		OutputErrorString(" => %s\n", szPathForCss);
		bRet = FALSE;
	}
	return bRet;
}

UINT GetLBAfromClusterNumber(
	PEXFAT pExFat,
	UINT uiClusterNum
) {
	return pExFat->ClusterHeapOffset + pExFat->SectorsPerClusterShift * (uiClusterNum - 2);
}
