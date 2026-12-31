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
#include "execIoctl.h"
#include "execScsiCmd.h"
#include "execScsiCmdforDVD.h"
#include "execScsiCmdforFileSystem.h"
#include "get.h"
#include "output.h"
#include "outputScsiCmdLogforCD.h"
#include "outputScsiCmdLogforDVD.h"
#include "_external/ps3auth/auth_service.h"

#define GAMECUBE_SIZE		(712880)
#define NR_SIZE				(716464)
#define WII_SL_SIZE			(2294912)
#define RVT_SL_SIZE			(2298496)
#define WII_DL_SIZE			(4155840)
#define RVT_DL_SIZE			(4171711)
#define XBOX_SIZE			(3820880)
#define XBOX_LAYER_BREAK	(1913776)
#define XGD2_LAYER_BREAK	(1913760)
#define XGD3_LAYER_BREAK	(2133520)

BOOL ReadDVDReverse(
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	LPCTSTR pszFullPath,
	INT nStartLBA,
	INT nLastLBA
) {
	FILE* fpRev = CreateOrOpenFile(
		pszFullPath, _T("_reverse"), NULL, NULL, NULL, _T(".iso"), _T("wb"), 0, 0);
	if (!fpRev) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	BOOL bRet = TRUE;
	LPBYTE pBuf = NULL;
	try {
		if (NULL == (pBuf = (LPBYTE)calloc(
			DISC_MAIN_DATA_SIZE + pDevice->AlignmentMask, sizeof(BYTE)))) {
			OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
			throw FALSE;
		}
		LPBYTE lpBuf = (LPBYTE)ConvParagraphBoundary(pDevice, pBuf);

		CDB::_READ12 cdb = {};
		cdb.OperationCode = SCSIOP_READ12;
		FOUR_BYTE transferLen;
		transferLen.AsULong = 1;
		REVERSE_BYTES(&cdb.TransferLength, &transferLen);
		if (pExtArg->byFua) {
			cdb.ForceUnitAccess = TRUE;
		}

		BYTE byScsiStatus = 0;
		UINT uiRetryCnt = 0;
		FOUR_BYTE LBA;
		for (INT nLBA = nLastLBA; nStartLBA <= nLBA; nLBA--) {
			LBA.AsULong = (UINT)nLBA;
			REVERSE_BYTES(&cdb.LogicalBlock, &LBA);

			if (!ScsiPassThroughDirect(pExtArg, pDevice, &cdb, CDB12GENERIC_LENGTH, lpBuf,
				SCSI_XFER_IN, DISC_MAIN_DATA_SIZE, &byScsiStatus, _T(__FUNCTION__), __LINE__, TRUE)
				|| byScsiStatus >= SCSISTAT_CHECK_CONDITION) {
				if (++uiRetryCnt <= pExtArg->uiMaxRereadNum) {
					OutputLog(standardOut | fileMainError, "Read retry from %d (Pass %u/%u)\n", nLBA, uiRetryCnt, pExtArg->uiMaxRereadNum);
					nLBA += (INT)transferLen.AsULong;
					continue;
				}
				else {
					if (pExtArg->byPadSector) {
						OutputLog(standardOut | fileMainError, "Padded by 0x%02X\n", pExtArg->uiPadNum);
						FillMemory(lpBuf, DISC_MAIN_DATA_SIZE * transferLen.AsULong, (INT)pExtArg->uiPadNum);
						uiRetryCnt = 0;
					}
					else {
						OutputString("Retry NG\n");
						throw FALSE;
					}
				}
			}
			fwrite(lpBuf, sizeof(BYTE), (size_t)DISC_MAIN_DATA_SIZE, fpRev);
			if (ferror(fpRev)) {
				OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
				throw FALSE;
			}
			OutputString("\rCreating _reverse.iso(LBA) %8d/%8d", nLBA, nLastLBA);
		}
		OutputString("\n");
		FcloseAndNull(fpRev);

		FILE* fp = CreateOrOpenFile(
			pszFullPath, NULL, NULL, NULL, NULL, _T(".iso"), _T("wb"), 0, 0);
		if (!fp) {
			OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
			throw FALSE;
		}
		fpRev = CreateOrOpenFile(
			pszFullPath, _T("_reverse"), NULL, NULL, NULL, _T(".iso"), _T("rb"), 0, 0);
		if (!fpRev) {
			OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
			return FALSE;
		}
		INT nTotal = nLastLBA - nStartLBA + 1;
		for (INT i = 1; i <= nTotal; i++) {
			_fseeki64(fpRev, -DISC_MAIN_DATA_SIZE * (LONGLONG)i, SEEK_END);
			if (fread(lpBuf, sizeof(BYTE), DISC_MAIN_DATA_SIZE, fpRev) < DISC_MAIN_DATA_SIZE) {
				OutputErrorString("Failed to read [F:%s][L:%d]\n", _T(__FUNCTION__), __LINE__);
				return FALSE;
			}
			fwrite(lpBuf, sizeof(BYTE), DISC_MAIN_DATA_SIZE, fp);
			OutputString("\rCreating iso(LBA) %8d/%8d", i, nTotal);
		}
		OutputString("\n");
		FcloseAndNull(fp);
	}
	catch (BOOL ret) {
		bRet = ret;
	}
	FreeAndNull(pBuf);
	FcloseAndNull(fpRev);
	return bRet;
}

BOOL ReadDVD(
	PEXEC_TYPE pExecType,
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	PDISC pDisc,
	LPCTSTR pszFullPath,
	INT nStartLBA,
	INT nLastLBA,
	PHASH pHash
) {
	_TCHAR szFnameAndExt[_MAX_FNAME + _MAX_EXT] = {};
	FILE* fp = CreateOrOpenFile(
		pszFullPath, NULL, NULL, szFnameAndExt, NULL, _T(".iso"), _T("wb"), 0, 0);
	if (!fp) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	if (IsXbox(pExecType) && pExtArg->byNoSkipSS) {
		pDisc->PROTECT.byExist = physicalErr;
	}
	BOOL bRet = TRUE;
	LPBYTE pBuf = NULL;
	try {
		if (NULL == (pBuf = (LPBYTE)calloc(
			pDevice->uiMaxTransferLength + pDevice->AlignmentMask, sizeof(BYTE)))) {
			OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
			throw FALSE;
		}
		LPBYTE lpBuf = (LPBYTE)ConvParagraphBoundary(pDevice, pBuf);
		CDB::_READ12 cdb = {};
		cdb.OperationCode = SCSIOP_READ12;
		if (pExtArg->byFua) {
			cdb.ForceUnitAccess = TRUE;
		}
		UINT uiLayer0MiddleZone =
			pDisc->DVD.uiXboxStartPsn - pDisc->DVD.uiDVDStartPsn - pDisc->DVD.uiLayer0SectorLength;
		UINT uiLayer1MiddleZone = uiLayer0MiddleZone;
		INT nTotalLength = pDisc->SCSI.nAllLength;
		if (*pExecType == xbox) {
			OutputDiscLog(OUTPUT_DHYPHEN_PLUS_STR("TotalLength")
				"\t    L0 + L1 data: %7d (%#x)\n"
				"\t+      L1 Middle: %7u (%#x)\n"
				"\t+       L1 Video: %7u (%#x)\n"
				"\t------------------------------------\n"
				, nTotalLength, (UINT)nTotalLength
				, uiLayer1MiddleZone, uiLayer1MiddleZone
				, pDisc->DVD.uiLayer1SectorLength, pDisc->DVD.uiLayer1SectorLength
			);
			nTotalLength += (INT)(uiLayer1MiddleZone + pDisc->DVD.uiLayer1SectorLength);
			OutputDiscLog(
				"\t                  %7d (%#x)\n", nTotalLength, (UINT)nTotalLength);
#if 1
			if (nTotalLength > 4000000) {
				INT nAdditional = 4096;
				nTotalLength += nAdditional;
				OutputDiscLog(
						"\t+     Additional: %7d (%#x)\n"
						"\t------------------------------------\n"
						"\t                  %7d (%#x)\n"
						, nAdditional, (UINT)nAdditional, nTotalLength, (UINT)nTotalLength
				);
			}
#endif
			OutputDiscLog("\tLayerBreak: %7u (L0 Video: %u, L0 Middle: %u, L0 Game: %u)\n"
				, pDisc->DVD.uiLayer0SectorLength + uiLayer0MiddleZone + pDisc->DVD.uiXboxLayer0SectorLength
				, pDisc->DVD.uiLayer0SectorLength, uiLayer0MiddleZone, pDisc->DVD.uiXboxLayer0SectorLength
			);
		}
		else if (*pExecType == xboxswap) {
			pDisc->SCSI.nAllLength = XBOX_SIZE + (INT)pDisc->DVD.uiXboxSwapOfs;
			nTotalLength = pDisc->SCSI.nAllLength;
		}
		else if (*pExecType == xgd2swap || *pExecType == xgd3swap) {
			pDisc->SCSI.nAllLength = pExtArg->nAllSectors + (INT)pDisc->DVD.uiXboxSwapOfs;
			nTotalLength = pDisc->SCSI.nAllLength;
		}
		if (!ReadDVDForFileSystem(pExecType, pExtArg, pDevice, pDisc, &cdb, lpBuf)) {
			throw FALSE;
		}
#ifndef _WIN32
		// The disc can't be mounted while its device is opened exclusively, so use the sizes of the directory records
		if (*pExecType == dvd && pDisc->DVD.ui64FileSize > 8547991552) {
			OutputLog(standardOut | fileDisc, "Detected disguised file size: %llu\n", pDisc->DVD.ui64FileSize);
		}
#endif
		if (pDisc->DVD.protect != noProtect) {
			if (ExecReadingKey(pDevice, pDisc->DVD.protect, pszFullPath)) {
				OutputDiscLog("Outputted to _xxxKey.txt\n\n");
			}
			else {
				OutputDiscLog("Failed to get _xxxKey.txt\n\n");
			}
		}
		if (pExtArg->byAnchorVolumeDescriptorPointer) {
			nTotalLength = pDisc->SCSI.nAllLength;
		}
		if (*pExecType == xbox) {
			if (!ReadXBOXFileSystem(pExtArg, pDevice, pDisc->DVD.uiXboxStartPsn - pDisc->DVD.uiDVDStartPsn)) {
				throw FALSE;
			}
		}
		else if (*pExecType == bd) {
			BOOL bPs3DiscSfb = FALSE;
			if (pDisc->BD.nLBAForPs3DiscSfb != 0) {
				bPs3DiscSfb = ReadPs3DiscSfb(pExtArg, pDevice, pDisc, &cdb, lpBuf);
			}
			for (INT i = 0; i < MAX_PARAMSFO_NUM; i++) {
				if (pDisc->BD.nLBAForParamSfo[i] != 0) {
					if (!ReadPs3ParamSfo(pExtArg, pDevice, pDisc, &cdb, lpBuf, i)) {
						throw FALSE;
					}
				}
				else {
					break;
				}
			}
			BOOL bPs3DiscPup = FALSE;
			if (pDisc->BD.nLBAForPup != 0) {
				bPs3DiscPup = ReadPs3Pup(pExtArg, pDevice, pDisc, &cdb, lpBuf);
			}
			if (IsValidPS3Drive(pDevice) && (bPs3DiscSfb || bPs3DiscPup)) {
				auth_result result = {};
				INT nRet = auth_service_run(pDevice, select_cmd::get, &result);
				if (nRet == 0) {
					OutputDiscLog(
						"Get it from the disc, using PS3 drive\n"
						"Data1: %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X\n"
						"Data2: %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X\n"
						, result.enc_a[0], result.enc_a[1], result.enc_a[2], result.enc_a[3], result.enc_a[4], result.enc_a[5], result.enc_a[6], result.enc_a[7]
						, result.enc_a[8], result.enc_a[9], result.enc_a[10], result.enc_a[11], result.enc_a[12], result.enc_a[13], result.enc_a[14], result.enc_a[15]
						, result.enc_b[0], result.enc_b[1], result.enc_b[2], result.enc_b[3], result.enc_b[4], result.enc_b[5], result.enc_b[6], result.enc_b[7]
						, result.enc_b[8], result.enc_b[9], result.enc_b[10], result.enc_b[11], result.enc_b[12], result.enc_b[13], result.enc_b[14], result.enc_b[15]
					);
					OutputDiscLog(
						"Decrypted\n"
						"Data1: %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X\n"
						, result.dec_a[0], result.dec_a[1], result.dec_a[2], result.dec_a[3], result.dec_a[4], result.dec_a[5], result.dec_a[6], result.dec_a[7]
						, result.dec_a[8], result.dec_a[9], result.dec_a[10], result.dec_a[11], result.dec_a[12], result.dec_a[13], result.dec_a[14], result.dec_a[15]
					);
					if (result.dec_b[12] == 0 && result.dec_b[13] == 0 && result.dec_b[14] == 0 && result.dec_b[15] == 0) {
						OutputDiscLog(
							"Data2: %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X\n"
							, result.dec_b[0], result.dec_b[1], result.dec_b[2], result.dec_b[3], result.dec_b[4], result.dec_b[5], result.dec_b[6], result.dec_b[7]
							, result.dec_b[8], result.dec_b[9], result.dec_b[10], result.dec_b[11], result.dec_b[12], result.dec_b[13], result.dec_b[14], result.dec_b[15]
						);
					}
					else {
						OutputDiscLog(
							"Data2: %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X XX XX XX XX\n"
							, result.dec_b[0], result.dec_b[1], result.dec_b[2], result.dec_b[3], result.dec_b[4], result.dec_b[5], result.dec_b[6], result.dec_b[7]
							, result.dec_b[8], result.dec_b[9], result.dec_b[10], result.dec_b[11]
						);
					}
				}
//				return TRUE;
			}
		}
		FlushLog();
		CalcInit(pExtArg, &pHash->pHashChunk[pHash->uiIndex]);

		INT nFirstErrorLBA = 0;
		INT nLastErrorLBA = 0;
		BOOL bErrorForward = FALSE;
		BOOL bErrorBack = FALSE;
		UINT uiErrorForwardTimes = 0;
		UINT uiErrorBackTimes = 0;
		BOOL bSetErrorSectorRange = FALSE;

		BYTE byScsiStatus = 0;
		INT i = 0;
		UINT uiRetryCnt = 0;

		FOUR_BYTE transferLen;
		transferLen.AsULong = pDevice->uiMaxTransferLength / DISC_MAIN_DATA_SIZE;
		REVERSE_BYTES(&cdb.TransferLength, &transferLen);
		if (pDisc->PROTECT.byExist == arccos || pDisc->PROTECT.byExist == ripGuard ||
			pExtArg->byPadSector || pExtArg->byRange) {
			transferLen.AsULong = 1;
			REVERSE_BYTES(&cdb.TransferLength, &transferLen);
		}
		UINT uiTransferLenOrg = transferLen.AsULong;
		FOUR_BYTE LBA;
		INT nStart = 0;
		INT nLast = pDisc->SCSI.nAllLength;
		if (pExtArg->byRange) {
			nStart = nStartLBA;
			nLast = nLastLBA;
			nTotalLength = nLastLBA;
		}

		for (INT nLBA = nStart; nLBA < nLast; nLBA += (INT)transferLen.AsULong) {
			if (IsXbox(pExecType)) {
				if ((nLBA == XBOX_LAYER_BREAK && *pExecType == xboxswap) ||
					(nLBA == XGD2_LAYER_BREAK && *pExecType == xgd2swap) || 
					(nLBA == XGD3_LAYER_BREAK && *pExecType == xgd3swap)) {
					nLBA += (INT)pDisc->DVD.uiXboxSwapOfs;
					transferLen.AsULong = (UINT)(uiTransferLenOrg);
					REVERSE_BYTES(&cdb.TransferLength, &transferLen);
				}
				if (pDisc->DVD.securitySectorRange[i][0] <= (UINT)nLBA &&
					(UINT)nLBA <= pDisc->DVD.securitySectorRange[i][1] + 1) {
					if ((UINT)nLBA == pDisc->DVD.securitySectorRange[i][1] + 1) {
						i++;
						if (pExtArg->byNoSkipSS) {
							bSetErrorSectorRange = FALSE;
							transferLen.AsULong = uiTransferLenOrg;
							REVERSE_BYTES(&cdb.TransferLength, &transferLen);
						}
					}
					else {
						if (pExtArg->byNoSkipSS) {
							transferLen.AsULong = 1;
							REVERSE_BYTES(&cdb.TransferLength, &transferLen);
						}
						else {
							if (transferLen.AsULong != uiTransferLenOrg) {
								transferLen.AsULong = uiTransferLenOrg;
								REVERSE_BYTES(&cdb.TransferLength, &transferLen);
							}
							ZeroMemory(lpBuf, DISC_MAIN_DATA_SIZE * transferLen.AsULong);
							WriteBufWithCalc(pExtArg, lpBuf, DISC_MAIN_DATA_SIZE, transferLen.AsULong, fp, pHash);
							continue;
						}
					}
				}
				else if (transferLen.AsULong > pDisc->DVD.securitySectorRange[i][0] - (UINT)nLBA) {
					transferLen.AsULong = pDisc->DVD.securitySectorRange[i][0] - (UINT)nLBA;
					REVERSE_BYTES(&cdb.TransferLength, &transferLen);
				}
			}

			if (*pExecType == xboxswap && transferLen.AsULong > (UINT)(XBOX_LAYER_BREAK - nLBA) && XBOX_LAYER_BREAK - nLBA != 0) {
				transferLen.AsULong = (UINT)(XBOX_LAYER_BREAK - nLBA);
				REVERSE_BYTES(&cdb.TransferLength, &transferLen);
			}
			else if (*pExecType == xgd2swap && transferLen.AsULong > (UINT)(XGD2_LAYER_BREAK - nLBA) && XGD2_LAYER_BREAK - nLBA != 0) {
				transferLen.AsULong = (UINT)(XGD2_LAYER_BREAK - nLBA);
				REVERSE_BYTES(&cdb.TransferLength, &transferLen);
			}
			else if (*pExecType == xgd3swap && transferLen.AsULong > (UINT)(XGD3_LAYER_BREAK - nLBA) && XGD3_LAYER_BREAK - nLBA != 0) {
				transferLen.AsULong = (UINT)(XGD3_LAYER_BREAK - nLBA);
				REVERSE_BYTES(&cdb.TransferLength, &transferLen);
			}
			else if (transferLen.AsULong != 1 && pDisc->PROTECT.byExist == physicalErr &&
				IsValidProtectedSector(pDisc, nLBA - 1, GetReadErrorFileIdx(pExtArg, pDisc, nLBA))) {
				transferLen.AsULong = 1;
				REVERSE_BYTES(&cdb.TransferLength, &transferLen);
			}
			else if (transferLen.AsULong > (UINT)(pDisc->SCSI.nAllLength - nLBA)) {
				transferLen.AsULong = (UINT)(pDisc->SCSI.nAllLength - nLBA);
				REVERSE_BYTES(&cdb.TransferLength, &transferLen);
			}

			if ((pDisc->PROTECT.byExist == physicalErr || pDisc->PROTECT.byExist == arccos || pDisc->PROTECT.byExist == ripGuard)
				&& nFirstErrorLBA != 0 && nFirstErrorLBA <= nLBA && nLBA <= nLastErrorLBA) {
				FillMemory(lpBuf, DISC_MAIN_DATA_SIZE * transferLen.AsULong, 0x00);
				WriteBufWithCalc(pExtArg, lpBuf, DISC_MAIN_DATA_SIZE, transferLen.AsULong, fp, pHash);
				if (nLBA == nLastErrorLBA) {
					nFirstErrorLBA = 0;
					OutputLog(standardOut | fileMainError, "Reset 1st error LBA\n");
				}
				continue;
			}
			LBA.AsULong = (UINT)nLBA;
			REVERSE_BYTES(&cdb.LogicalBlock, &LBA);

			if (!ScsiPassThroughDirect(pExtArg, pDevice, &cdb, CDB12GENERIC_LENGTH, lpBuf,
				SCSI_XFER_IN, DISC_MAIN_DATA_SIZE * transferLen.AsULong, &byScsiStatus, _T(__FUNCTION__), __LINE__, TRUE)
				|| byScsiStatus >= SCSISTAT_CHECK_CONDITION) {
				if (IsXbox(pExecType) && !(pDisc->DVD.securitySectorRange[i][0] <= (UINT)nLBA &&
					(UINT)nLBA <= pDisc->DVD.securitySectorRange[i][1] + 1)) {
					if (++uiRetryCnt <= pExtArg->uiMaxRereadNum) {
						nLBA -= (INT)transferLen.AsULong;
						OutputLog(standardOut | fileMainError,
							"This sector is out of the ss ranges. Read retry (Pass %u/%u)\n", uiRetryCnt, pExtArg->uiMaxRereadNum);
						continue;
					}
					else {
						OutputLog(standardOut | fileMainError, "Retry NG\n");
						throw FALSE;
					}
				}
				
				if (pDisc->PROTECT.byExist == physicalErr || pDisc->PROTECT.byExist == arccos || pDisc->PROTECT.byExist == ripGuard) {
					if (IsXbox(pExecType) && bSetErrorSectorRange &&
						nLastErrorLBA <= nLBA && nLBA <= (INT)pDisc->DVD.securitySectorRange[i][1]) {
						if (++uiErrorForwardTimes <= pExtArg->uiMaxRereadNum) {
							OutputLog(standardOut | fileMainError
								, "Reread this sector: %u/%u\n"
								, uiErrorForwardTimes, pExtArg->uiMaxRereadNum);
							nLBA--;
							continue;
						}
						else {
							uiErrorForwardTimes = 0;
							bSetErrorSectorRange = FALSE;
							OutputLog(standardOut | fileMainError, "Reread NG -> Filled with 0x00\n");
							FillMemory(lpBuf, DISC_MAIN_DATA_SIZE * transferLen.AsULong, 0x00);
							WriteBufWithCalc(pExtArg, lpBuf, DISC_MAIN_DATA_SIZE, transferLen.AsULong, fp, pHash);
							continue;
						}
					}
					if (!bErrorBack) {
						if (nFirstErrorLBA == 0) {
							if (++uiErrorForwardTimes <= pExtArg->uiMaxRereadNum) {
								OutputLog(standardOut | fileMainError
									, "Reread this 1st error sector: %u/%u\n"
									, uiErrorForwardTimes, pExtArg->uiMaxRereadNum);
								nLBA--;
								continue;
							}
							uiErrorForwardTimes = 0;
							OutputLog(standardOut | fileMainError, "Set 1st error LBA\n");
							nFirstErrorLBA = nLBA;
							bErrorForward = TRUE;
						}
						if (pExtArg->uiSkipSectors) {
							nLBA += (INT)(pExtArg->uiSkipSectors - 1);
						}
						continue;
					}
					else {
						if (++uiErrorBackTimes <= pExtArg->uiMaxRereadNum) {
							nLBA--;
							continue;
						}
						nLastErrorLBA = nLBA;
						nLBA = nFirstErrorLBA - 1;
						OutputLog(standardOut | fileDisc, "Error sectors range: LBA %d to %d = %d -> Filled with 0x00\n"
							, nFirstErrorLBA, nLastErrorLBA, nLastErrorLBA - nFirstErrorLBA + 1);
						FlushLog();
						bErrorBack = FALSE;
						bSetErrorSectorRange = TRUE;
						continue;
					}
				}
				else if (++uiRetryCnt <= pExtArg->uiMaxRereadNum) {
					OutputLog(standardOut | fileMainError, "Read retry from %d (Pass %u/%u)\n", nLBA, uiRetryCnt, pExtArg->uiMaxRereadNum);
					nLBA -= (INT)transferLen.AsULong;
					continue;
				}
				else {
					if (pExtArg->byPadSector) {
						OutputLog(standardOut | fileMainError, "Padded by 0x%02X\n", pExtArg->uiPadNum);
						FillMemory(lpBuf, DISC_MAIN_DATA_SIZE * transferLen.AsULong, (INT)pExtArg->uiPadNum);
						uiRetryCnt = 0;
					}
					else {
						OutputString("Retry NG\n");
						throw FALSE;
					}
				}
			}

			if (bErrorForward) {
				bErrorForward = FALSE;
				bErrorBack = TRUE;
				if (uiErrorForwardTimes) {
					OutputLog(standardOut | fileMainError, "Reread OK\n");
				}
				uiErrorForwardTimes = 0;
			}
			if (bErrorBack) {
				if (nFirstErrorLBA < nLBA) {
					OutputLog(standardOut | fileMainError, STR_LBA "Read back a sector\n", nLBA, (UINT)nLBA);
					nLBA -= 2;
					uiErrorBackTimes = 0;
					continue;
				}
				else if (nFirstErrorLBA == nLBA) {
					nFirstErrorLBA = 0;
					bErrorBack = FALSE;
					OutputLog(standardOut | fileMainError, "%d is read. Reset 1st error LBA\n", nLBA);
				}
			}
			if (uiRetryCnt) {
				OutputLog(standardOut | fileMainError, "LBA %d is retry OK\n", nLBA);
				uiRetryCnt = 0;
			}
			WriteBufWithCalc(pExtArg, lpBuf, DISC_MAIN_DATA_SIZE, transferLen.AsULong, fp, pHash);
			if (ferror(fp)) {
				OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
				throw FALSE;
			}
			OutputString("\rCreating iso(LBA) %8u/%8d", (UINT)nLBA + (UINT)transferLen.AsULong, nTotalLength);
		}
		if (*pExecType == xbox) {
			if (!SetLockState(pExtArg, pDevice, 0)) {
				throw FALSE;
			}
			transferLen.AsULong = uiTransferLenOrg;
			ZeroMemory(lpBuf, DISC_MAIN_DATA_SIZE * transferLen.AsULong);
			UINT uiEndOfMiddle = (UINT)pDisc->SCSI.nAllLength + uiLayer1MiddleZone;
#if 1
			if (nTotalLength > 4000000) {
				uiEndOfMiddle += 4096;
			}
#endif
			for (UINT j = (UINT)pDisc->SCSI.nAllLength; j < uiEndOfMiddle; j += transferLen.AsULong) {
				if (transferLen.AsULong > uiEndOfMiddle - j) {
					transferLen.AsULong = uiEndOfMiddle - j;
				}
				WriteBufWithCalc(pExtArg, lpBuf, DISC_MAIN_DATA_SIZE, transferLen.AsULong, fp, pHash);
				OutputString("\rCreating iso(LBA) %8u/%8d", j + (UINT)transferLen.AsULong, nTotalLength);
			}
			transferLen.AsULong = uiTransferLenOrg;
			REVERSE_BYTES(&cdb.TransferLength, &transferLen);
			UINT uiEndOfDvd = pDisc->DVD.uiLayer0SectorLength + pDisc->DVD.uiLayer1SectorLength;

			FOUR_BYTE tmpLen;
			for (tmpLen.AsULong = pDisc->DVD.uiLayer0SectorLength; tmpLen.AsULong < uiEndOfDvd; tmpLen.AsULong += transferLen.AsULong) {
				if (transferLen.AsULong > uiEndOfDvd - tmpLen.AsULong) {
					transferLen.AsULong = uiEndOfDvd - tmpLen.AsULong;
					REVERSE_BYTES(&cdb.TransferLength, &transferLen);
				}
				REVERSE_BYTES(&cdb.LogicalBlock, &tmpLen);
				if (!ScsiPassThroughDirect(pExtArg, pDevice, &cdb, CDB12GENERIC_LENGTH, lpBuf,
					SCSI_XFER_IN, DISC_MAIN_DATA_SIZE * transferLen.AsULong, &byScsiStatus, _T(__FUNCTION__), __LINE__, TRUE)
					|| byScsiStatus >= SCSISTAT_CHECK_CONDITION) {
					throw FALSE;
				}
				WriteBufWithCalc(pExtArg, lpBuf, DISC_MAIN_DATA_SIZE, transferLen.AsULong, fp, pHash);
				OutputString("\rCreating iso(LBA) %8u/%8d", uiEndOfMiddle + pDisc->DVD.uiLayer1SectorLength, nTotalLength);
			}
		}
		_tcsncpy(pHash->pHashChunk[pHash->uiIndex].szFnameAndExt, szFnameAndExt, sizeof(szFnameAndExt));
		pHash->pHashChunk[pHash->uiIndex].ui64FileSize = DISC_MAIN_DATA_SIZE * (UINT64)nTotalLength;
		OutputString("\n");
	}
	catch (BOOL ret) {
		bRet = ret;
	}
	FreeAndNull(pBuf);
	FcloseAndNull(fp);
	return bRet;
}

static BOOL IsSupported0xE7Type1(
	PDEVICE pDevice
) {
	if (!strncmp(pDevice->szProductId, "RW/DVD GCC-4160N", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "RW/DVD GCC-4240N", DRIVE_PRODUCT_ID_SIZE)
		) {
		return TRUE;
	}
	return FALSE;
}

static BOOL IsSupported0xE7Type2_1(
	PDEVICE pDevice
) {
	if (!strncmp(pDevice->szProductId, "RW/DVD GCC-4241N", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "RW/DVD_GCC-4241N", DRIVE_PRODUCT_ID_SIZE)
		) {
		return TRUE;
	}
	return FALSE;
}

static BOOL IsSupported0xE7Type2_2(
	PDEVICE pDevice
) {
	if (!strncmp(pDevice->szProductId, "RW/DVD GCC-4242N", DRIVE_PRODUCT_ID_SIZE)
		) {
		return TRUE;
	}
	return FALSE;
}

static BOOL IsSupported0xE7Type3(
	PDEVICE pDevice
) {
	if (!strncmp(pDevice->szProductId, "CDRW/DVD GCC4244", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "CDRW/DVD GCC4247", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM GDR8083N", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM GDR8084N", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "RW/DVD GCC-4243N", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "RW/DVD GCC-4244N", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "RW/DVD GCC-4246N", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "RW/DVD GCC-4247N", DRIVE_PRODUCT_ID_SIZE)
		) {
		return TRUE;
	}
	return FALSE;
}

static BOOL IsSupported0xE7Type4(
	PDEVICE pDevice
) {
	if (// comfirmed
		!strncmp(pDevice->szProductId, "DVD-ROM DU10N   ", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM GDR8082N", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM GDR8161B", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM GDR8162B", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM GDR8163B", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM GDR8164B", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM GDR-T10N", DRIVE_PRODUCT_ID_SIZE) ||
		// not comfirmed
		!strncmp(pDevice->szProductId, "CDRW-DVD GCCT10N", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "CDRW-DVD GCCT20N", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM DH10N   ", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM DH16NS10", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM DP10N   ", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM DTA0N   ", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM DU90N   ", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM GDR-D10N", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM GDR-D20N", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM GDR-M10N", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM GDR-R10N", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM GDR-T20N", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM GDR3120L", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM GDR8085N", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM GDR8087N", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM GDRH10N ", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "DVD-ROM GDRH20N ", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "RW/DVD GCC-5241P", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "RW/DVD GCC-C10N ", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "RW/DVD GCC-C20N ", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "RW/DVD GCC-M10N ", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "RW/DVD GCC-T10N ", DRIVE_PRODUCT_ID_SIZE) ||
		!strncmp(pDevice->szProductId, "RW/DVD GCC-T20N ", DRIVE_PRODUCT_ID_SIZE)
		) {
		return TRUE;
	}
	return FALSE;
}

static BOOL IsSupported0xE7(
	PDEVICE pDevice
) {
	if (IsSupported0xE7Type1(pDevice) ||
		IsSupported0xE7Type2_1(pDevice) ||
		IsSupported0xE7Type2_2(pDevice) ||
		IsSupported0xE7Type3(pDevice) ||
		IsSupported0xE7Type4(pDevice)) {
		return TRUE;
	}
	return FALSE;
}

static BOOL IsNintendoDisc(
	PDISC pDisc
) {
	if (pDisc->SCSI.nAllLength == GAMECUBE_SIZE ||
		pDisc->SCSI.nAllLength == NR_SIZE ||
		pDisc->SCSI.nAllLength == WII_SL_SIZE ||
		pDisc->SCSI.nAllLength == RVT_SL_SIZE ||
		pDisc->SCSI.nAllLength == WII_DL_SIZE ||
		pDisc->SCSI.nAllLength == RVT_DL_SIZE
		) {
		return TRUE;
	}
	return FALSE;
}

BOOL ReadDVDRaw(
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	PDISC pDisc,
	LPCTSTR pszFullPath,
	INT nStartLBA,
	INT nLastLBA,
	PHASH pHash
) {
//#define TEST_WII
#ifdef TEST_WII
	ReadWiiPartition(pDevice, pszFullPath);
	return TRUE;
#endif
	FILE* fpRaw = NULL;
	_TCHAR szMode[4] = _T("wb");
	if (pExtArg->byResume || pExtArg->byFix) {
		_tcscpy(szMode, _T("rb+"));
	}
	_TCHAR szFnameAndExtRaw[_MAX_FNAME + _MAX_EXT] = {};
	_TCHAR pszOutPath[_MAX_PATH] = {};

	if (NULL == (fpRaw = CreateOrOpenFile(pszFullPath, NULL, pszOutPath, szFnameAndExtRaw, NULL, _T(".raw"), szMode, 0, 0))) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}

	FILE* fpIso = NULL;
	_TCHAR szFnameAndExtIso[_MAX_FNAME + _MAX_EXT] = {};
	LPBYTE pBuf = NULL;
	BOOL bRet = TRUE;
	BOOL bNintendoDisc = IsNintendoDisc(pDisc);
	UINT uiSectorSize = DVD_RAW_SECTOR_SIZE_2064;
	INT nLast = pDisc->SCSI.nAllLength;
	BOOL bScrambled = FALSE;
	LPBYTE workBuf = NULL; // for sector size 2304

	try {
		if (!bNintendoDisc) {
			if (NULL == (fpIso = CreateOrOpenFile(pszFullPath, NULL, NULL, szFnameAndExtIso, NULL, _T(".iso"), _T("wb"), 0, 0))) {
				OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
				throw FALSE;
			}
		}
		FOUR_BYTE transferLen;
		transferLen.AsULong = 16;
		UINT memBlkSize = 1;
		if (NULL == (pBuf = (LPBYTE)calloc(
			(size_t)uiSectorSize * transferLen.AsULong * 5 + pDevice->AlignmentMask, sizeof(BYTE)))) {
			OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
			throw FALSE;
		}
		LPBYTE lpBuf = (LPBYTE)ConvParagraphBoundary(pDevice, pBuf);
		INT nCmdType = 0;
		UINT baseAddr = 0x80000000;
		BYTE cdblen = CDB10GENERIC_LENGTH;
		// for dumping from memory
		BYTE CacheCmd[CDB12GENERIC_LENGTH] = {};

		INT nDriveSampleOffset = 0;
		if (!GetDriveOffsetAuto(pDevice, &nDriveSampleOffset)) {
			GetDriveOffsetManually(&nDriveSampleOffset);
		}
		// Panasonic MN103S chip
		if (IsSupported0xE7(pDevice)) {
			if (IsSupported0xE7Type1(pDevice)) {
				// address which data frame is cached
				// a08000 - a0ffff (8000), a13000 - a1ffff (d000), a23000 - a2ffff (d000)
				// a48000 - a4ffff (8000), a53000 - a5ffff (d000), a63000 - a6ffff (d000)
				// a88000 - a8ffff (8000), a93000 - a9ffff (d000), aa3000 - aaffff (d000)
				// ac8000 - acffff (8000), ad3000 - adffff (d000), ae3000 - aeffff (d000)
				// b08000 - b0ffff (8000), b13000 - b1ffff (d000), b23000 - b2ffff (d000)
				//  :
				baseAddr = 0xa13000;
				nCmdType = 1;
			}
			else if (IsSupported0xE7Type2_1(pDevice)) {
				transferLen.AsULong = 4;
				baseAddr -= 0x810 * transferLen.AsULong;
				nCmdType = 2;
			}
			else if (IsSupported0xE7Type2_2(pDevice)) {
				baseAddr -= 0x810 * transferLen.AsULong;
				nCmdType = 2;
			}
			else if (IsSupported0xE7Type3(pDevice) || IsSupported0xE7Type4(pDevice)) {
				memBlkSize = 5;
				nCmdType = 1;
			}
			// https://web.archive.org/web/20080629151440/http://www.xboxhacker.net/index.php?option=com_smf&Itemid=33&topic=76.msg1656;topicseen#msg1656
			CacheCmd[0] = 0xE7; // vendor specific command
			CacheCmd[1] = 0x48; // H
			CacheCmd[2] = 0x49; // I
			CacheCmd[3] = 0x54; // T
			CacheCmd[4] = 0x01; // read MCU memory sub-command
			CacheCmd[10] = HIBYTE(LOWORD(uiSectorSize * transferLen.AsULong));
			CacheCmd[11] = LOBYTE(LOWORD(uiSectorSize * transferLen.AsULong));
			cdblen = CDB12GENERIC_LENGTH;
		}
		else {
			if (!GetReadBufParamAndSize(pDevice, CacheCmd, &uiSectorSize, &bScrambled)) {
				throw FALSE;
			}
			if (uiSectorSize == 768) {
				uiSectorSize = DVD_RAW_SECTOR_SIZE_2304; // 2400h * 4 / transferLen.AsULong
				if (NULL == (workBuf = (LPBYTE)calloc(uiSectorSize * transferLen.AsULong, sizeof(BYTE)))) {
					OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
					throw FALSE;
				}
			}
			CacheCmd[6] = LOBYTE(HIWORD(uiSectorSize * transferLen.AsULong));
			CacheCmd[7] = HIBYTE(LOWORD(uiSectorSize * transferLen.AsULong));
			CacheCmd[8] = LOBYTE(LOWORD(uiSectorSize * transferLen.AsULong));
		}
		OutputString("Rawdump command [0]:%#04x [1]:%#04x [2]:%#04x, Sector size:%u, Scrambled:%s\n"
			, CacheCmd[0], CacheCmd[1], CacheCmd[2], uiSectorSize, bScrambled == 1 ? _T("Yes") : _T("No"));

		// for dumping from the disc
		CDB::_READ12 ReadCdb = {};
		ReadCdb.OperationCode = SCSIOP_READ12;
		REVERSE_BYTES(&ReadCdb.TransferLength, &transferLen);

		if (bNintendoDisc && IsSupported0xE7(pDevice)) {
			if ((pDisc->SCSI.nAllLength == WII_SL_SIZE || pDisc->SCSI.nAllLength == WII_DL_SIZE)) {
				OutputString(
					"[INFO] If you want to decrypt the dumped iso file, you need to put key.bin in the same place as DiscImageCreator.exe\n"
					"key.bin is 16 bytes, crc32 is fc8bf576\n"
				);
			}
			ReadCdb.Streaming = TRUE;
		}
		else {
			ReadCdb.ForceUnitAccess = TRUE;
		}
		FlushLog();

		UINT transferAndMemSize = transferLen.AsULong * memBlkSize;
		INT nLBA = 0;
		UINT sectorNum = 0x30000;
		if (pExtArg->byFix) {
			UINT pos = pDisc->DVD.fixNum * 16;
			nLBA = (INT)pos;
			sectorNum += pos;
		}
		if (pExtArg->byResume) {
			INT64 size = (INT64)GetFileSize64(0, fpRaw);
			_fseeki64(fpRaw, size - (LONGLONG)uiSectorSize, SEEK_SET);
			if (fread(lpBuf, sizeof(BYTE), uiSectorSize, fpRaw) < uiSectorSize) {
				OutputErrorString("Failed to read [F:%s][L:%d]\n", _T(__FUNCTION__), __LINE__);
				return FALSE;
			}
			_fseeki64(fpRaw, size, SEEK_SET);
			sectorNum = MAKEUINT(MAKEWORD(lpBuf[3], lpBuf[2]), MAKEWORD(lpBuf[1], 0)) + 1;
			OutputString("Start resuming -> Last sector num: %6x\n", sectorNum);
			nLBA = (INT)(size / (LONGLONG)uiSectorSize);
			_fseeki64(fpRaw, 0, SEEK_SET);
			for (UINT n = 0x30000; n < sectorNum; n += transferAndMemSize) {
				if (fread(lpBuf, sizeof(BYTE), uiSectorSize * transferAndMemSize, fpRaw) < uiSectorSize * transferAndMemSize) {
					OutputErrorString("Failed to read [F:%s][L:%d]\n", _T(__FUNCTION__), __LINE__);
					return FALSE;
				}
				UINT num = MAKEUINT(MAKEWORD(lpBuf[3], lpBuf[2]), MAKEWORD(lpBuf[1], 0));
				if (n != num) {
					OutputString("\nDetected bad sector. Expected sector num: %6x, Got sector num: %6x\n", n, num);
					sectorNum = n;
					_fseeki64(fpRaw, ((LONGLONG)sectorNum - 0x30000) * (LONGLONG)uiSectorSize, SEEK_SET);
					UINT64 tmpPos = (UINT64)_ftelli64(fpRaw);
					nLBA = (INT)(tmpPos / uiSectorSize);
					break;
				}
				OutputString("\rChecking sector num: %6x", n);
			}
			OutputString("\n");
		}
		CalcInit(pExtArg, &pHash->pHashChunk[pHash->uiIndex]);

		UINT poly = 0x80000011; /* x^32 + x^31 + x^4 + 1 */
		UINT edcLut[UCHAR_MAX + 1] = {};
		for (UINT i = 0; i <= UCHAR_MAX; i++) {
			UINT edc = i;
			for (INT k = 0; k < 32; k++) {
				if (edc & 0x80000000) {
					edc = (edc << 1) ^ poly;
				}
				else {
					edc <<= 1;
				}
			}
			edcLut[i] = edc;
//			OutputString("edcLut: %08x\n", edc);
		}

		BYTE byScsiStatus = 0;
		UINT readAddrForHG[] = {
			baseAddr + 0 * transferLen.AsULong * uiSectorSize,
			baseAddr + 1 * transferLen.AsULong * uiSectorSize,
			baseAddr + 2 * transferLen.AsULong * uiSectorSize,
			baseAddr + 3 * transferLen.AsULong * uiSectorSize,
			baseAddr + 4 * transferLen.AsULong * uiSectorSize
		};
		UINT uiReadSize = (UINT)DISC_MAIN_DATA_SIZE * transferLen.AsULong;
		UINT uiRawReadSize = uiSectorSize * transferLen.AsULong;
		UINT uiOfs[] = {
			0, uiSectorSize, uiSectorSize * 2, uiSectorSize * 3, uiSectorSize * 4,
			uiSectorSize * 5, uiSectorSize * 6, uiSectorSize * 7, uiSectorSize * 8,
			uiSectorSize * 9, uiSectorSize * 10, uiSectorSize * 11, uiSectorSize * 12,
			uiSectorSize * 13, uiSectorSize * 14, uiSectorSize * 15
		};
		UINT uiRetryCnt = 0;
		BOOL bRetry = FALSE;
		BOOL bReadErr = FALSE;
		BYTE prevId = 0;
		FOUR_BYTE LBA;
		UINT uiEdcPos = DVD_RAW_SECTOR_SIZE_2064 - 4;
		BOOL bOutputMsg = TRUE;
		if (pDevice->byPlxtrDrive && bNintendoDisc) {
			bOutputMsg = FALSE;
		}
		if (pExtArg->byRange) {
			CONST INT nRemainder = nStartLBA % (INT)transferLen.AsULong;
			if (nRemainder) {
				OutputString("[INFO] startLBA of /ra must be a multiple of 16. It's fixed %d -> %d\n"
					, nStartLBA, nStartLBA - nRemainder);
				nStartLBA -= nRemainder;
			}
			nLBA = nStartLBA;
			nLast = nLastLBA;
			sectorNum = (UINT)(0x30000 + nStartLBA);
		}
		for (; nLBA < nLast; nLBA += (INT)transferAndMemSize) {
			if (pExtArg->byFix) {
				_fseeki64(fpRaw, (LONGLONG)uiSectorSize * nLBA, SEEK_SET);
			}
			if ((INT)sectorNum == nLast + 0x30000) {
				break;
			}
			if ((INT)transferAndMemSize > nLast - nLBA) {
				if (memBlkSize != 1) {
					memBlkSize = (UINT)(nLast - nLBA) / transferLen.AsULong;
				}
				else {
					transferLen.AsULong = (UINT)(nLast - nLBA);
					uiReadSize = DISC_MAIN_DATA_SIZE * transferLen.AsULong;
					uiRawReadSize = uiSectorSize * transferLen.AsULong;
					REVERSE_BYTES(&ReadCdb.TransferLength, &transferLen);

					if (IsSupported0xE7(pDevice)) {
						CacheCmd[10] = HIBYTE(LOWORD(uiSectorSize * transferLen.AsULong));
						CacheCmd[11] = LOBYTE(LOWORD(uiSectorSize * transferLen.AsULong));
					}
					else {
						CacheCmd[6] = LOBYTE(HIWORD(uiSectorSize * transferLen.AsULong));
						CacheCmd[7] = HIBYTE(LOWORD(uiSectorSize * transferLen.AsULong));
						CacheCmd[8] = LOBYTE(LOWORD(uiSectorSize * transferLen.AsULong));
					}
				}
				transferAndMemSize = transferLen.AsULong * memBlkSize;
			}
			LBA.AsULong = (UINT)nLBA;
			REVERSE_BYTES(&ReadCdb.LogicalBlock, &LBA);
			// store the data frame to the drive cache memory
			if (!ScsiPassThroughDirect(pExtArg, pDevice, &ReadCdb, CDB12GENERIC_LENGTH, lpBuf,
				SCSI_XFER_IN, uiReadSize, &byScsiStatus, _T(__FUNCTION__), __LINE__, bOutputMsg)
				|| byScsiStatus >= SCSISTAT_CHECK_CONDITION) {
				if (IsSupported0xE7(pDevice)) {
					FillMemory(lpBuf, uiSectorSize * transferAndMemSize, 0x00);
					fwrite(lpBuf, sizeof(BYTE), (size_t)uiSectorSize * transferLen.AsULong, fpRaw);
					sectorNum += transferAndMemSize;
					bReadErr = TRUE;
					continue;
				}
				else if (!(pDevice->byPlxtrDrive && bNintendoDisc)) {
					if (++uiRetryCnt <= pExtArg->uiMaxRereadNum) {
						OutputLog(standardOut | fileMainError
							, "Read retry from %d (Pass %u/%u)\n", nLBA, uiRetryCnt, pExtArg->uiMaxRereadNum);
						nLBA -= (INT)transferAndMemSize;
						continue;
					}
					else {
						bRet = FALSE;
						break;
					}
				}
			}
			BOOL bCheckSectorNum = TRUE;
			UINT gotSectorNum = 0;
			BYTE id = 0;
			for (UINT i = 0; i < memBlkSize; i++) {
				if (nCmdType == 1) {
					CacheCmd[6] = HIBYTE(HIWORD(readAddrForHG[i]));
					CacheCmd[7] = LOBYTE(HIWORD(readAddrForHG[i]));
					CacheCmd[8] = HIBYTE(LOWORD(readAddrForHG[i]));
					CacheCmd[9] = LOBYTE(LOWORD(readAddrForHG[i]));
				}
				else if (nCmdType == 2) {
					if (uiRetryCnt == 0) {
						baseAddr += 0x810 * transferLen.AsULong;
						if (baseAddr == 0x80008100) {
							baseAddr = 0x80000000;
						}
					}
					CacheCmd[6] = HIBYTE(HIWORD(baseAddr));
					CacheCmd[7] = LOBYTE(HIWORD(baseAddr));
					CacheCmd[8] = HIBYTE(LOWORD(baseAddr));
					CacheCmd[9] = LOBYTE(LOWORD(baseAddr));
				}

				UINT uiOfs2 = uiRawReadSize * i;
				// read the drive cache memory
				if (!ScsiPassThroughDirect(pExtArg, pDevice, CacheCmd, cdblen, lpBuf + uiOfs2,
					SCSI_XFER_IN, uiRawReadSize, &byScsiStatus, _T(__FUNCTION__), __LINE__, TRUE)
					|| byScsiStatus >= SCSISTAT_CHECK_CONDITION) {
#if 1
					throw FALSE;
#else
					CacheCmd[2] += 1;
					OutputString("Rawdump command [0]:%#04x [1]:%#04x [2]:%#04x\n", CacheCmd[0], CacheCmd[1], CacheCmd[2]);
					continue;
#endif
				}
				if (uiSectorSize == DVD_RAW_SECTOR_SIZE_2304) {
					/*
						   0   40   80   c0    100  140  180  1c0    200  240  280  2c0 |  300  340  380  3c0
						 400  440  480  4c0    500  540  580  5c0    600  640  680  6c0 |  700  740  780  7c0
						 800  840  880  8c0    900  940  980  9c0    a00  a40  a80  ac0 |  b00  b40  b80  bc0
						-------------------------------------------------------------------------------------
						 c00  c40  c80  cc0    d00  d40  d80  dc0 |  e00  e40  e80  ec0    f00  f40  f80  fc0
						1000 1040 1080 10c0   1100 1140 1180 11c0 | 1200 1240 1280 12c0   1300 1340 1380 13c0
						1400 1440 1480 14c0   1500 1540 1580 15c0 | 1600 1640 1680 16c0   1700 1740 1780 17c0
						-------------------------------------------------------------------------------------
						1800 1840 1880 18c0 | 1900 19c0 1980 19c0   1a00 1a40 1a80 1ac0   1b00 1b40 1b80 1bc0
						1c00 1c40 1c80 1cc0 | 1d00 1d40 1d80 1dc0   1e00 1e40 1e80 1ec0   1f00 1f40 1f80 1fc0
						2000 2040 2080 20c0 | 2100 2140 2180 21c0   2200 2240 2280 22c0   2300 2340 2380 23c0
					*/
					for (INT j = 0; j < 4; j++) {
						for (INT m = 0, n = 0; m < 0x10; m++, n += 0xc0) {
							memcpy(workBuf + n + 0x2400 * j, lpBuf + 0x40 * m + 0x2400 * j, 0x40);
							memcpy(workBuf + 0x40 + n + 0x2400 * j, lpBuf + 0x400 + 0x40 * m + 0x2400 * j, 0x40);
							memcpy(workBuf + 0x80 + n + 0x2400 * j, lpBuf + 0x800 + 0x40 * m + 0x2400 * j, 0x40);
						}
						for (INT m = 0, n = 0; m < 0x10; m++, n += 0xc0) {
							memcpy(workBuf + 0xc00 + n + 0x2400 * j, lpBuf + 0xc00 + 0x40 * m + 0x2400 * j, 0x40);
							memcpy(workBuf + 0xc40 + n + 0x2400 * j, lpBuf + 0x1000 + 0x40 * m + 0x2400 * j, 0x40);
							memcpy(workBuf + 0xc80 + n + 0x2400 * j, lpBuf + 0x1400 + 0x40 * m + 0x2400 * j, 0x40);
						}
						for (INT m = 0, n = 0; m < 0x10; m++, n += 0xc0) {
							memcpy(workBuf + 0x1800 + n + 0x2400 * j, lpBuf + 0x1800 + 0x40 * m + 0x2400 * j, 0x40);
							memcpy(workBuf + 0x1840 + n + 0x2400 * j, lpBuf + 0x1c00 + 0x40 * m + 0x2400 * j, 0x40);
							memcpy(workBuf + 0x1880 + n + 0x2400 * j, lpBuf + 0x2000 + 0x40 * m + 0x2400 * j, 0x40);
						}
					}
					memcpy(lpBuf, workBuf, uiSectorSize * transferLen.AsULong);
				}
				for (UINT j = 0; j < transferLen.AsULong; j++) {
					UINT uiOfs3 = uiOfs2 + uiOfs[j];
//					OutputMainChannel(fileMainInfo, lpBuf + uiOfs3, NULL, nLBA, uiSectorSize * transferLen.AsULong);
					id = lpBuf[uiOfs3];
					gotSectorNum = MAKEUINT(MAKEWORD(lpBuf[3 + uiOfs3]
						, lpBuf[2 + uiOfs3]), MAKEWORD(lpBuf[1 + uiOfs3], 0));

					if ((id & 0x11) == 1 && (prevId & 0x11) == 0) {
						OutputString("\nLayer is changed: %02x -> %02x\n", prevId, id);
						sectorNum = gotSectorNum - j - i * transferLen.AsULong;
					}
					else if (sectorNum != gotSectorNum - j - i * transferLen.AsULong) {
						OutputLog(standardError | fileMainError
							, " Expected sector num: %6x, Got sector num: %6x [%u/%u][%u/%u] "
							, sectorNum, gotSectorNum - j - i * (UINT)transferLen.AsULong, j, (UINT)transferLen.AsULong, i, memBlkSize);
						OutputMainErrorLog("\n");
						bCheckSectorNum = FALSE;
						break;
					}
					prevId = id;
					PUCHAR src = lpBuf + uiOfs3;
					LPBYTE main = src + 0xc;
					INT nRealLBA = nLBA + (INT)(j + i * transferLen.AsULong);
//					OutputMainChannel(fileMainInfo, src, NULL, nLBA + j, uiSectorSize);
					OutputDVDHeader(src, uiSectorSize, nRealLBA, bNintendoDisc);

					if (!bNintendoDisc && !bScrambled) {
						UINT edc = 0;
						UINT uiEdcCalcSize = DVD_RAW_SECTOR_SIZE_2064 - 4;
						while (uiEdcCalcSize--) {
							edc = (edc << 8) ^ edcLut[((edc >> 24) ^ (*src++)) & 0xFF];
						}
						UINT sectorEdc = MAKEUINT(MAKEWORD(lpBuf[uiOfs3 + uiEdcPos + 3]
							, lpBuf[uiOfs3 + uiEdcPos + 2]), MAKEWORD(lpBuf[uiOfs3 + uiEdcPos + 1], lpBuf[uiOfs3 + uiEdcPos]));
						if (edc != sectorEdc) {
							OutputLog(standardError | fileMainError
								, STR_LBA "EDC does not match. CalcEDC: %08x, SectorEDC: %08x\n", nRealLBA, (UINT)nRealLBA, edc, sectorEdc);
						}
						else {
							fwrite(main, sizeof(BYTE), DISC_MAIN_DATA_SIZE, fpIso);
							CalcHash(pExtArg, &pHash->pHashChunk[pHash->uiIndex + 1], main, DISC_MAIN_DATA_SIZE);
							OutputMainInfoWithLBALog("CalcEDC: %08x, SectorEDC: %08x\n", nRealLBA, 0, edc, sectorEdc);
						}
					}
				}

				if (!bCheckSectorNum) {
					break;
				}
			}
			if (bCheckSectorNum) {
				if (uiRetryCnt) {
					OutputLog(standardOut | fileMainError, "LBA %d is retry OK\n", nLBA);
					uiRetryCnt = 0;
				}
				WriteBufWithCalc(pExtArg, lpBuf, uiSectorSize * memBlkSize, transferLen.AsULong, fpRaw, pHash);
				sectorNum += transferAndMemSize;
			}
			else {
				if (++uiRetryCnt == pExtArg->uiMaxRereadNum) {
					OutputString("Max Reread %u. LBA: %7d\n", uiRetryCnt, nLBA);
					if (!bRetry && (IsSupported0xE7Type2_1(pDevice) || IsSupported0xE7Type2_2(pDevice))) {
						transferLen.AsULong = 1;
						transferAndMemSize = transferLen.AsULong * memBlkSize;
						uiReadSize = DISC_MAIN_DATA_SIZE * transferLen.AsULong;
						uiRawReadSize = uiSectorSize * transferLen.AsULong;
						baseAddr = 0x7FFFF7F0;
						nLBA = (INT)sectorNum - 0x30000 - 2;
						uiRetryCnt = 0;
						CacheCmd[10] = HIBYTE(LOWORD(uiSectorSize * transferLen.AsULong));
						CacheCmd[11] = LOBYTE(LOWORD(uiSectorSize * transferLen.AsULong));
						REVERSE_BYTES(&ReadCdb.TransferLength, &transferLen);
						bRetry = TRUE;
						continue;
					}
					else {
						bRet = FALSE;
						break;
					}
				}
				OutputString("Reread %u. LBA: %7d\n", uiRetryCnt, nLBA);
			}
			if (uiRetryCnt || IsNintendoDisc(pDisc)) {
				if (IsSupported0xE7(pDevice)) {
					INT tmp = nLBA - (INT)transferAndMemSize;
					if (bReadErr) {
						tmp = nLBA;
						bReadErr = FALSE;
					}
					if (tmp < 0) {
						if (IsSupported0xE7Type1(pDevice)) {
							tmp = 16;
						}
						else if (IsSupported0xE7Type2_1(pDevice) ||
							IsSupported0xE7Type2_2(pDevice) ||
							IsSupported0xE7Type3(pDevice) ||
							IsSupported0xE7Type4(pDevice)
							) {
							tmp = 0;
						}
					}
					if (uiRetryCnt) {
						if (nCmdType == 1) {
							nLBA = tmp;
						}
#if 1
						else if (!bRetry && nCmdType == 2) {
							if (uiRetryCnt == 1) {
								nLBA = tmp;
							}
							else if (uiRetryCnt == 2) {
								nLBA -= 16;
							}
							else if (uiRetryCnt == 4) {
								nLBA -= 24;
							}
							else if (uiRetryCnt == 7) {
								nLBA -= 32;
							}
							else if (uiRetryCnt == 11) {
								nLBA -= 40;
							}
							else if (uiRetryCnt == 16) {
								nLBA -= 48;
							}
							else if (uiRetryCnt == 22) {
								nLBA -= 56;
							}
							else if (uiRetryCnt == 29) {
								nLBA -= 64;
							}
						}
						if (bRetry && nCmdType == 2) {
							if ((INT)(gotSectorNum - sectorNum) > 0) {
								nLBA -= 2;
							}
							else {
								nLBA = tmp + 1;
							}
						}
#endif
						else if (nCmdType == 3) {
							if ((INT)(gotSectorNum - sectorNum) > 0) {
								nLBA -= 32;
							}
						}
					}
					FOUR_BYTE tmpLBA;
					tmpLBA.AsULong = (UINT)tmp;
					REVERSE_BYTES(&ReadCdb.LogicalBlock, &tmpLBA);
					// delete cache memory
					if (!ScsiPassThroughDirect(pExtArg, pDevice, &ReadCdb, CDB12GENERIC_LENGTH, lpBuf,
						SCSI_XFER_IN, uiReadSize, &byScsiStatus, _T(__FUNCTION__), __LINE__, TRUE)
						|| byScsiStatus >= SCSISTAT_CHECK_CONDITION) {
						throw FALSE;
					}
				}
			}
			OutputString("\rCreating raw(LBA) %7d/%7d", nLBA + (INT)transferAndMemSize, nLast);
			if (pExtArg->byFix) {
				if (nLBA == (INT)pDisc->DVD.fixNum * 16 + (INT)transferAndMemSize) {
					break;
				}
			}
		}
		OutputString("\n");
	}
	catch (BOOL bErr) {
		bRet = bErr;
	}
	FreeAndNull(pBuf);
	FreeAndNull(workBuf);
	FcloseAndNull(fpRaw);

	if (bRet) {
		_tcsncpy(pHash->pHashChunk[pHash->uiIndex].szFnameAndExt, szFnameAndExtRaw, sizeof(szFnameAndExtRaw));
		pHash->pHashChunk[pHash->uiIndex].ui64FileSize = uiSectorSize * (UINT64)nLast;

		if (!bNintendoDisc && !bScrambled) {
			FcloseAndNull(fpIso);
			_tcsncpy(pHash->pHashChunk[pHash->uiIndex + 1].szFnameAndExt, szFnameAndExtIso, sizeof(szFnameAndExtIso));
			pHash->pHashChunk[pHash->uiIndex + 1].ui64FileSize = DISC_MAIN_DATA_SIZE * (UINT64)nLast;
		}

		if (bScrambled || bNintendoDisc) {
			INT nType = 0; // Nintendo Disc
			if (uiSectorSize == DVD_RAW_SECTOR_SIZE_2064 && !bNintendoDisc) {
				nType = 1; // 2064 bytes, scrambled
			}
			else if (uiSectorSize == DVD_RAW_SECTOR_SIZE_2236) {
				nType = 2; // 2236 bytes, scrambled
			}
			else if (uiSectorSize == DVD_RAW_SECTOR_SIZE_2304) {
				nType = 3; // 2304 bytes, scrambled
			}
			else if (uiSectorSize == DVD_RAW_SECTOR_SIZE_2384) {
				nType = 4; // 2384 bytes, scrambled
			}
			else if (uiSectorSize == DVD_RAW_SECTOR_SIZE_2816) {
				nType = 5; // 2816 bytes, scrambled
			}

			_TCHAR str[_MAX_PATH * 4 + 64] = {};
			if (GetUnscCmd(str, SIZE_OF_ARRAY(str), pszOutPath, nType)) {
				bRet = _tsystem(str);
				// unscrambler error code
				// 0 == no error
				// 1 == failed open .raw
				// 2 == failed open .iso
				// 3 == no enough cache space for this seed
				// 6 == can't write to .iso
				// frame num == no seed found for recording frame xx
				// frame num == error unscrambling recording frame xx
				OutputString("ret = %d\n", bRet);
				if (bRet == 0) {
					if (pDisc->DVD.discType == gamecube) {
						bRet = ReadNintendoFileSystem(pDevice, pszFullPath, gamecube);
					}
					else if (pDisc->DVD.discType == wii) {
						bRet = ReadWiiPartition(pDevice, pszFullPath);
					}
					else {
						bRet = TRUE;
					}
				}
			}
		}
	}
	return bRet;
}

#define CMI_SIZE (sizeof(DVD_DESCRIPTOR_HEADER) + sizeof(DVD_COPYRIGHT_MANAGEMENT_DESCRIPTOR))
BOOL ReadDVDForCMI(
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	PDISC pDisc
) {
#ifdef _WIN32
	_declspec(align(4)) BYTE pBuf[CMI_SIZE] = {};
#else
	__attribute__((aligned(4))) BYTE pBuf[CMI_SIZE] = {};
#endif

	CDB::_READ_DVD_STRUCTURE cdb = {};
	cdb.OperationCode = SCSIOP_READ_DVD_STRUCTURE;
	cdb.Format = DvdMaxDescriptor;
	TWO_BYTE size;
	size.AsUShort = CMI_SIZE;
	REVERSE_BYTES_SHORT(&cdb.AllocationLength, &size);
	OutputDiscLog(OUTPUT_DHYPHEN_PLUS_STR("CopyrightManagementInformation"));

	BOOL bRet = TRUE;
	BYTE byScsiStatus = 0;
	FOUR_BYTE LBA;
	for (LBA.AsULong = 0; LBA.AsULong < (ULONG)pDisc->SCSI.nAllLength; LBA.AsULong++) {
		REVERSE_BYTES(&cdb.RMDBlockNumber, &LBA);
		if (!ScsiPassThroughDirect(pExtArg, pDevice, &cdb, CDB12GENERIC_LENGTH, pBuf,
			SCSI_XFER_IN, size.AsUShort, &byScsiStatus, _T(__FUNCTION__), __LINE__, TRUE)
			|| byScsiStatus >= SCSISTAT_CHECK_CONDITION) {
			OutputDiscWithLBALog("Read error\n", (INT)LBA.AsULong);
		}
		else {
			OutputDVDCopyrightManagementInformation(
				(PDVD_COPYRIGHT_MANAGEMENT_DESCRIPTOR)(pBuf + sizeof(DVD_DESCRIPTOR_HEADER)), (INT)LBA.AsULong);
		}
		OutputString(
			"\rWriting CMI log(LBA) %8u/%8d", (UINT)LBA.AsULong, pDisc->SCSI.nAllLength - 1);
	}
	OutputString("\n");
	return bRet;
}

BOOL ExecReadingKey(
	PDEVICE pDevice,
	_PROTECT_TYPE_DVD protect,
	LPCTSTR pszPath
) {
	if (!CloseHandle(pDevice->hDevice)) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	BOOL bRet = TRUE;
	try {
		_TCHAR str[_MAX_PATH * 3 + 32] = {};
		INT ret = 0;
		if (GetDVDProtectionCmd(pDevice, str, SIZE_OF_ARRAY(str), protect, pszPath)) {
			ret = _tsystem(str);
			if (ret != 0) {
				throw FALSE;
			}
		}
		else {
			throw FALSE;
		}
	}
	catch (BOOL bErr) {
		bRet = bErr;
	}
	if (!GetHandle(pDevice)) {
		return FALSE;
	}
	return bRet;
}

//#define ControlDataZoneTEST
static BOOL OutputControlDataZone(
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	PDISC pDisc,
	LPCTSTR pszFullPath
) {
	_TCHAR szPath[_MAX_PATH] = {};
	_TCHAR szOutPath[_MAX_PATH] = {};
	BYTE lpBuf[DVD_RAW_SECTOR_SIZE_2064 * 16] = {};
	FILE* fpCdzRaw = NULL;

#ifdef ControlDataZoneTEST
	_tcsncpy(szOutPath, _T("E:\\!logs\\test_CDZ.raw"), SIZE_OF_ARRAY(szOutPath) - 1);
#else
	_tcsncpy(szPath, pszFullPath, SIZE_OF_ARRAY(szPath) - 1);

	fpCdzRaw = CreateOrOpenFile(szPath, _T("_CDZ"), szOutPath, NULL, NULL, _T(".raw"), _T("wb"), 0, 0);
	if (!fpCdzRaw) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	BYTE CacheCmd[CDB12GENERIC_LENGTH] = {};
	CacheCmd[0] = SCSIOP_READ_DATA_BUFF;
	CacheCmd[1] = 0x02;
	CacheCmd[6] = LOBYTE(HIWORD(DVD_RAW_SECTOR_SIZE_2064 * 16));
	CacheCmd[7] = HIBYTE(LOWORD(DVD_RAW_SECTOR_SIZE_2064 * 16));
	CacheCmd[8] = LOBYTE(LOWORD(DVD_RAW_SECTOR_SIZE_2064 * 16));

	BYTE byScsiStatus = 0;
	// read the drive cache memory
	if (!ScsiPassThroughDirect(pExtArg, pDevice, CacheCmd, CDB10GENERIC_LENGTH, lpBuf,
		SCSI_XFER_IN, DVD_RAW_SECTOR_SIZE_2064 * 16, &byScsiStatus, _T(__FUNCTION__), __LINE__, TRUE)
		|| byScsiStatus >= SCSISTAT_CHECK_CONDITION) {
	}
	fwrite(lpBuf, sizeof(BYTE), DVD_RAW_SECTOR_SIZE_2064 * 16, fpCdzRaw);
	FcloseAndNull(fpCdzRaw);
	ZeroMemory(lpBuf, DVD_RAW_SECTOR_SIZE_2064 * 16);
#endif
	BOOL bRet = -1;
	_TCHAR str[_MAX_PATH * 4 + 64] = {};
	if (GetUnscCmd(str, SIZE_OF_ARRAY(str), szOutPath, 1)) {
		bRet = _tsystem(str);
		if (bRet == 0) {
			fpCdzRaw = CreateOrOpenFile(szOutPath, NULL, NULL, NULL, NULL, _T(".iso"), _T("rb"), 0, 0);
			if (!fpCdzRaw) {
				OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
				return FALSE;
			}
			if (fread(lpBuf, sizeof(BYTE), DISC_MAIN_DATA_SIZE * 16, fpCdzRaw) < DISC_MAIN_DATA_SIZE * 16) {
				OutputErrorString("Failed to read [F:%s][L:%d]\n", _T(__FUNCTION__), __LINE__);
				return FALSE;
			}
			FcloseAndNull(fpCdzRaw);

			UINT uiSectorLen = 0;
			OutputDVDStructureFormat(pDisc, DvdPhysicalDescriptor, DISC_MAIN_DATA_SIZE, lpBuf, &uiSectorLen, 0);
			pDisc->SCSI.nAllLength = (INT)uiSectorLen;

			OutputDVDStructureFormat(pDisc, DvdManufacturerDescriptor, DISC_MAIN_DATA_SIZE, lpBuf + DISC_MAIN_DATA_SIZE, &uiSectorLen, 0);
			// 14 * 2048 sectors of the rest are "Content provider information". It's all zero bytes. See Ecma-267 p.37
		}
	}
	bRet = bRet == 0 ? TRUE : FALSE;
	return bRet;
}

#define DVD_STRUCTURE_SIZE (sizeof(DVD_DESCRIPTOR_HEADER) + (sizeof(DVD_STRUCTURE_LIST_ENTRY) * 0xff))
BOOL ReadDiscStructure(
	PEXEC_TYPE pExecType,
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	PDISC pDisc,
	LPCTSTR pszFullPath,
	PHASH pHash
) {
#ifdef _WIN32
	_declspec(align(4)) BYTE pBuf[DVD_STRUCTURE_SIZE] = {};
#else
	__attribute__((aligned(4))) BYTE pBuf[DVD_STRUCTURE_SIZE] = {};
#endif
	CDB::_READ_DVD_STRUCTURE cdb = {};
	cdb.OperationCode = SCSIOP_READ_DVD_STRUCTURE;
	if (*pExecType == bd) {
		cdb.Reserved1 = 1; // media type
	}
	cdb.Format = 0xff;
	TWO_BYTE Size;
	Size.AsUShort = DVD_STRUCTURE_SIZE;
	REVERSE_BYTES_SHORT(&cdb.AllocationLength, &Size);

	BYTE byScsiStatus = 0;
	if (!ScsiPassThroughDirect(pExtArg, pDevice, &cdb, CDB12GENERIC_LENGTH,
		pBuf, SCSI_XFER_IN, Size.AsUShort, &byScsiStatus, _T(__FUNCTION__), __LINE__, TRUE)
		|| byScsiStatus >= SCSISTAT_CHECK_CONDITION) {
		return FALSE;
	}
	TWO_BYTE descLen;
	// DVD_DESCRIPTOR_HEADER is 4 bytes, but the first 2 bytes are the length of the descriptor, so we read it as a WORD
	descLen.AsUShort = MAKEWORD(pBuf[1], pBuf[0]);
	WORD wDataSize = (WORD)(descLen.AsUShort - sizeof(descLen.AsUShort));
	WORD wEntrySize = (WORD)(wDataSize / sizeof(DVD_STRUCTURE_LIST_ENTRY));

	_TCHAR szPath[_MAX_PATH] = {};
	_TCHAR szOutPathPFI[_MAX_PATH] = {};
	_TCHAR szOutPathDMI[_MAX_PATH] = {};
	_TCHAR szOutPathPIC[_MAX_PATH] = {};
	_TCHAR szFnameAndExtPFI[_MAX_FNAME + _MAX_EXT] = {};
	_TCHAR szFnameAndExtDMI[_MAX_FNAME + _MAX_EXT] = {};
	_TCHAR szFnameAndExtPIC[_MAX_FNAME + _MAX_EXT] = {};
	FILE* fpPfi = NULL;
	FILE* fpDmi = NULL;
	FILE* fpPic = NULL;

	if (*pExecType == dvd || *pExecType == xbox) {
		_tcsncpy(szPath, pszFullPath, SIZE_OF_ARRAY(szPath) - 1);
		fpPfi = CreateOrOpenFile(szPath, _T("_PFI"), szOutPathPFI, szFnameAndExtPFI, NULL, _T(".bin"), _T("wb"), 0, 0);
		if (!fpPfi) {
			OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
			return FALSE;
		}
		_tcsncpy(szPath, pszFullPath, SIZE_OF_ARRAY(szPath) - 1);
		fpDmi = CreateOrOpenFile(szPath, _T("_DMI"), szOutPathDMI, szFnameAndExtDMI, NULL, _T(".bin"), _T("wb"), 0, 0);
		if (!fpDmi) {
			FcloseAndNull(fpPfi);
			OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
			return FALSE;
		}
	}
	else if (*pExecType == bd) {
		_tcsncpy(szPath, pszFullPath, SIZE_OF_ARRAY(szPath) - 1);
		fpPic = CreateOrOpenFile(szPath, _T("_PIC"), szOutPathPIC, szFnameAndExtPIC, NULL, _T(".bin"), _T("wb"), 0, 0);
		if (!fpPic) {
			OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
			return FALSE;
		}
	}
	INT nPacCnt = 0; // BD, format 0x30
	INT nPacNum = 0; // BD, format 0x30
	BYTE pacIdList[256][4] = {}; // BD, format 0x30

	OutputDiscLog(OUTPUT_DHYPHEN_PLUS_STR("DiscStructure"));
	for (WORD i = 0; i < wEntrySize; i++) {
		CalcInit(pExtArg, &pHash->pHashChunk[pHash->uiIndex]);

		DVD_STRUCTURE_LIST_ENTRY entry = {};
		memcpy(&entry, pBuf + sizeof(DVD_DESCRIPTOR_HEADER) + sizeof(entry) * i, sizeof(entry));
		PDVD_STRUCTURE_LIST_ENTRY pEntry = &entry;
		// FormatLength is obsolete for late drive
//		WORD wFormatLen = MAKEWORD(pEntry->FormatLength[1], pEntry->FormatLength[0]);
		TWO_BYTE formatLen;
		formatLen.AsUShort = sizeof(DVD_DESCRIPTOR_HEADER);
		OutputDiscLog(
			"FormatCode: %02x, Sendable: %3s, Readable: %3s\n", 
			pEntry->FormatCode,	BOOLEAN_TO_STRING_YES_NO(pEntry->Sendable),
			BOOLEAN_TO_STRING_YES_NO(pEntry->Readable));
#if 0
		if (wFormatLen == 0) {
			OutputDiscLog("Skipped because length is 0\n\n");
			continue;
		}
#endif
		if (*pExecType == dvd || IsXbox(pExecType)) {
			if (pEntry->FormatCode == 0xff) {
				OutputDiscLog("Skipped\n\n");
				break;
			}
			else if (pEntry->FormatCode == 0x02) {
				continue; // skip output because disc key is random data
			}
			else if (pEntry->FormatCode == 0x03 && !pDisc->DVD.ucBca) {
				OutputDiscLog("Skipped because of no BCA data\n\n");
				continue;
			}
			else if (pEntry->FormatCode == 0x05) {
				OutputDiscLog("Skipped. If you see the detailed, use /c option\n\n");
				continue;
			}
			else if (pEntry->FormatCode == 0x06 || pEntry->FormatCode == 0x07) {
				if (pDisc->DVD.protect == cprm) {
					continue;
				}
				else {
					OutputDiscLog("Skipped because of DVD with CPRM only\n\n");
					continue;
				}
			}
			else if ((0x08 <= pEntry->FormatCode && pEntry->FormatCode <= 0x0b) &&
				pDisc->SCSI.wCurrentMedia != ProfileDvdRam) {
				OutputDiscLog("Skipped because of DVD-RAM only\n\n");
				continue;
			}
			else if ((0x0c <= pEntry->FormatCode && pEntry->FormatCode <= 0x10) &&
				(pDisc->SCSI.wCurrentMedia != ProfileDvdRecordable) &&
				(pDisc->SCSI.wCurrentMedia != ProfileDvdRewritable) &&
				(pDisc->SCSI.wCurrentMedia != ProfileDvdRWSequential)) {
				OutputDiscLog("Skipped because of DVD-R, RW only\n\n");
				continue;
			}
			else if ((pEntry->FormatCode == 0x11 || pEntry->FormatCode == 0x30) &&
				(pDisc->SCSI.wCurrentMedia != ProfileDvdPlusRW) &&
				(pDisc->SCSI.wCurrentMedia != ProfileDvdPlusR)) {
				OutputDiscLog("Skipped because of DVD+R, RW only\n\n");
				continue;
			}
			else if ((pEntry->FormatCode == 0x12 || pEntry->FormatCode == 0x15) &&
				(pDisc->SCSI.wCurrentMedia != ProfileHDDVDRom)) {
				OutputDiscLog("Skipped because of HD DVD only\n\n");
				continue;
			}
			else if ((0x20 <= pEntry->FormatCode && pEntry->FormatCode <= 0x24) &&
				pDisc->SCSI.wCurrentMedia != ProfileDvdDashRDualLayer) {
				OutputDiscLog("Skipped because of DVD-R DL only\n\n");
				continue;
			}
			else if ((pEntry->FormatCode == 0xc0) &&
				pDisc->SCSI.wCurrentMedia != ProfileDvdRewritable) {
				OutputDiscLog("Skipped because of DVD-R Rewritable only\n\n");
				continue;
			}
		}
		else if (*pExecType == bd) {
			if (pEntry->FormatCode == 0x03 && !pDisc->DVD.ucBca) {
				OutputDiscLog("Skipped because of no BCA data\n\n");
				continue;
			}
			else if ((pEntry->FormatCode == 0x08 || pEntry->FormatCode == 0x0a ||
				pEntry->FormatCode == 0x12) &&
				pDisc->SCSI.wCurrentMedia != ProfileBDRSequentialWritable &&
				pDisc->SCSI.wCurrentMedia != ProfileBDRRandomWritable &&
				pDisc->SCSI.wCurrentMedia != ProfileBDRewritable) {
				OutputDiscLog("Skipped because of BD-R, RW only\n\n");
				continue;
			}
		}
		if ((0x80 <= pEntry->FormatCode && pEntry->FormatCode <= 0x86)) {
			OutputDiscLog("AACS is not supported yet\n\n");
#if 0
			if (pDisc->DVD.protect != aacs) {
				OutputDiscLog("Skipped because of AACS disc only\n\n");
			}
#endif
			continue;
		}

		LPBYTE lpFormat = (LPBYTE)calloc(pDevice->uiMaxTransferLength, sizeof(BYTE));
		if (!lpFormat) {
			OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
			return FALSE;
		}
		cdb.LayerNumber = 0;
		cdb.Format = pEntry->FormatCode;
		REVERSE_BYTES_SHORT(&cdb.AllocationLength, &formatLen);

		if (!ScsiPassThroughDirect(pExtArg, pDevice, &cdb, CDB12GENERIC_LENGTH, 
			lpFormat, SCSI_XFER_IN, formatLen.AsUShort, &byScsiStatus, _T(__FUNCTION__), __LINE__, TRUE) ||
			byScsiStatus >= SCSISTAT_CHECK_CONDITION) {
			OutputLog(standardError | fileDisc
				, "FormatCode: %02x failed\n"
				"cdb: %02x, %02x, %02x, %02x, %02x, %02x, %02x, %02x, %02x, %02x, %02x, %02x\n"
				, pEntry->FormatCode, cdb.OperationCode, (UCHAR)(cdb.Reserved1 << 5 | cdb.Lun)
				, cdb.RMDBlockNumber[0], cdb.RMDBlockNumber[1], cdb.RMDBlockNumber[2], cdb.RMDBlockNumber[3]
				, cdb.LayerNumber, cdb.Format, cdb.AllocationLength[0], cdb.AllocationLength[1]
				, (UCHAR)(cdb.Reserved3 << 6 | cdb.AGID), cdb.Control);

			if (pExtArg->byRawDump && pEntry->FormatCode == DvdManufacturerDescriptor) {
				OutputControlDataZone(pExtArg, pDevice, pDisc, pszFullPath);
			}
			continue;
		}
		formatLen.AsUShort = (WORD)(MAKEWORD(lpFormat[1], lpFormat[0]) + 2); // 2 is size of "DVD_DESCRIPTOR_HEADER::Length" itself
		REVERSE_BYTES_SHORT(&cdb.AllocationLength, &formatLen);
		OutputDiscLog("FormatLength: %u\n", formatLen.AsUShort);

		if (!ScsiPassThroughDirect(pExtArg, pDevice, &cdb, CDB12GENERIC_LENGTH,
			lpFormat, SCSI_XFER_IN, formatLen.AsUShort, &byScsiStatus, _T(__FUNCTION__), __LINE__, TRUE) ||
			byScsiStatus >= SCSISTAT_CHECK_CONDITION) {
			OutputLog(standardError | fileDisc, "FormatCode: %02x failed\n", pEntry->FormatCode);
		}
		else {
			if (*pExecType == dvd || IsXbox(pExecType)) {
				if (*pExecType == dvd || *pExecType == xbox) {
					if (pEntry->FormatCode == DvdPhysicalDescriptor) {
						// PFI doesn't include the header
						fwrite(lpFormat + sizeof(DVD_DESCRIPTOR_HEADER), sizeof(BYTE), DISC_MAIN_DATA_SIZE, fpPfi);
						CalcHash(pExtArg, &pHash->pHashChunk[pHash->uiIndex], lpFormat + sizeof(DVD_DESCRIPTOR_HEADER), DISC_MAIN_DATA_SIZE);

						_tcsncpy(pHash->pHashChunk[pHash->uiIndex].szFnameAndExt, szFnameAndExtPFI, _MAX_FNAME + _MAX_EXT);
						pHash->pHashChunk[pHash->uiIndex].ui64FileSize = DISC_MAIN_DATA_SIZE;
						pHash->uiIndex++;
						FcloseAndNull(fpPfi);
					}
					else if (pEntry->FormatCode == DvdManufacturerDescriptor) {
						// DMI doesn't include the header
						fwrite(lpFormat + sizeof(DVD_DESCRIPTOR_HEADER), sizeof(BYTE), DISC_MAIN_DATA_SIZE, fpDmi);
						CalcHash(pExtArg, &pHash->pHashChunk[pHash->uiIndex], lpFormat + sizeof(DVD_DESCRIPTOR_HEADER), DISC_MAIN_DATA_SIZE);

						_tcsncpy(pHash->pHashChunk[pHash->uiIndex].szFnameAndExt, szFnameAndExtDMI, _MAX_FNAME + _MAX_EXT);
						pHash->pHashChunk[pHash->uiIndex].ui64FileSize = DISC_MAIN_DATA_SIZE;
						pHash->uiIndex++;
						FcloseAndNull(fpDmi);
#ifdef ControlDataZoneTEST
						OutputControlDataZone(pExtArg, pDevice, pDisc, pszFullPath, direction);
#endif
					}
				}
				UINT uiSectorLen = 0;
				OutputDVDStructureFormat(pDisc, pEntry->FormatCode, (WORD)(formatLen.AsUShort - sizeof(DVD_DESCRIPTOR_HEADER))
					, lpFormat + sizeof(DVD_DESCRIPTOR_HEADER), &uiSectorLen, cdb.LayerNumber);

				if (pEntry->FormatCode == DvdPhysicalDescriptor) {
					DVD_LAYER_DESCRIPTOR dvdpd = {};
					memcpy(&dvdpd, lpFormat + sizeof(DVD_DESCRIPTOR_HEADER), sizeof(dvdpd));
					// Parallel Track Path and Dual Layer
					if (dvdpd.TrackPath == 0 && dvdpd.NumberOfLayers == 1) {
						cdb.LayerNumber = 1;

						if (!ScsiPassThroughDirect(pExtArg, pDevice, &cdb, CDB12GENERIC_LENGTH,
							lpFormat, SCSI_XFER_IN, formatLen.AsUShort, &byScsiStatus, _T(__FUNCTION__), __LINE__, TRUE) ||
							byScsiStatus >= SCSISTAT_CHECK_CONDITION) {
							OutputLog(standardError | fileDisc, "FormatCode: %02x failed\n", pEntry->FormatCode);
							if (pEntry->FormatCode == DvdPhysicalDescriptor) {
								ReadTOC(pExtArg, pExecType, pDevice, pDisc, pszFullPath);
							}
						}
						else {
							UINT uiSectorLen2 = 0;
							OutputDVDStructureFormat(pDisc, pEntry->FormatCode, (WORD)(formatLen.AsUShort - sizeof(DVD_DESCRIPTOR_HEADER))
								, lpFormat + sizeof(DVD_DESCRIPTOR_HEADER), &uiSectorLen2, cdb.LayerNumber);
							OutputDiscLog("\tLayerAllSector: %7u (%#x)\n", uiSectorLen + uiSectorLen2, uiSectorLen + uiSectorLen2);
							uiSectorLen += uiSectorLen2;
						}
					}
					if (pDisc->SCSI.wCurrentMedia != ProfileDvdRam &&
						pDisc->SCSI.wCurrentMedia != ProfileDvdPlusR &&
						pDisc->SCSI.wCurrentMedia != ProfileHDDVDRam) {
						pDisc->SCSI.nAllLength = (INT)uiSectorLen;
					}
				}
				else if (pEntry->FormatCode == DvdManufacturerDescriptor && *pExecType == xbox) {
					OutputXboxManufacturingInfo(lpFormat + sizeof(DVD_DESCRIPTOR_HEADER));
				}
			}
			else if (*pExecType == bd) {
				if (pEntry->FormatCode == 0) {
					// PIC includes the header
					fwrite(lpFormat, sizeof(BYTE), formatLen.AsUShort, fpPic);
					CalcHash(pExtArg, &pHash->pHashChunk[pHash->uiIndex], lpFormat, formatLen.AsUShort);

					_tcsncpy(pHash->pHashChunk[pHash->uiIndex].szFnameAndExt, szFnameAndExtPIC, _MAX_FNAME + _MAX_EXT);
					pHash->pHashChunk[pHash->uiIndex].ui64FileSize = formatLen.AsUShort;
					pHash->uiIndex++;
					FcloseAndNull(fpPic);
				}
				else if (pEntry->FormatCode == 0x30) {
					if (nPacCnt == 0) {
						nPacNum = (MAKEWORD(lpFormat[1], lpFormat[0]) - 2) / 384;
					}
				}
				OutputBDStructureFormat(pDisc, pEntry->FormatCode,
					MAKEWORD(lpFormat[1], lpFormat[0]), lpFormat + sizeof(DVD_DESCRIPTOR_HEADER), nPacCnt);
				if (pEntry->FormatCode == 0x30) {
					if (nPacCnt == 0) {
						pacIdList[1][0] = 0xff;
						pacIdList[1][1] = 0xff;
						pacIdList[1][2] = 0xff;
						pacIdList[1][3] = 0xff;
						cdb.RMDBlockNumber[0] = pacIdList[1][0];
						cdb.RMDBlockNumber[1] = pacIdList[1][1];
						cdb.RMDBlockNumber[2] = pacIdList[1][2];
						cdb.RMDBlockNumber[3] = pacIdList[1][3];
						nPacCnt++;
						i--;
					}
					else if (nPacCnt == 1) {
						for (INT k = 2, m = 1; m <= nPacNum; k++, m++) {
							pacIdList[k][0] = lpFormat[4 * m];
							pacIdList[k][1] = lpFormat[5 * m];
							pacIdList[k][2] = lpFormat[6 * m];
							pacIdList[k][3] = lpFormat[7 * m];
						}
						cdb.RMDBlockNumber[0] = pacIdList[2][0];
						cdb.RMDBlockNumber[1] = pacIdList[2][1];
						cdb.RMDBlockNumber[2] = pacIdList[2][2];
						cdb.RMDBlockNumber[3] = pacIdList[2][3];
						nPacCnt++;
						i--;
					}
					else if (nPacCnt < nPacNum + 1) {
						cdb.RMDBlockNumber[0] = pacIdList[nPacCnt + 1][0];
						cdb.RMDBlockNumber[1] = pacIdList[nPacCnt + 1][1];
						cdb.RMDBlockNumber[2] = pacIdList[nPacCnt + 1][2];
						cdb.RMDBlockNumber[3] = pacIdList[nPacCnt + 1][3];
						nPacCnt++;
						i--;
					}
				}
			}
		}
		OutputDiscLog("\n");
		FreeAndNull(lpFormat);
	}
	// FormatCode: 00 failed (for gamecube. wii disc does success)
	if (pDisc->SCSI.nAllLength == 0) {
		if (pDisc->DVD.discType == DISC_TYPE_DVD::gamecube) {
			pDisc->SCSI.nAllLength = GAMECUBE_SIZE;
		}
		else {
			pDisc->SCSI.nAllLength = WII_SL_SIZE;
		}
	}
#if 0
	if (pDisc->DVD.discType == DISC_TYPE_DVD::gamecube || pDisc->DVD.discType == DISC_TYPE_DVD::wii) {
		BYTE bca[0xc0] = {};
		cdb.Reserved1 = 0;
		cdb.Lun = 0;
		cdb.RMDBlockNumber[0] = 0;
		cdb.RMDBlockNumber[1] = 0;
		cdb.RMDBlockNumber[2] = 0;
		cdb.RMDBlockNumber[3] = 0;
		cdb.LayerNumber = 0;
		cdb.Format = 0x03;
		cdb.AllocationLength[0] = 0;
		cdb.AllocationLength[1] = 0xc0;
		cdb.Reserved3 = 0;
		cdb.AGID = 0;
		cdb.Control = 0;
		if (!ScsiPassThroughDirect(pExtArg, pDevice, &cdb, CDB12GENERIC_LENGTH,
			bca, direction, 0x0c0, &byScsiStatus, _T(__FUNCTION__), __LINE__) ||
			byScsiStatus >= SCSISTAT_CHECK_CONDITION) {
			OutputLog(standardError | fileDisc
				, "Failed to read BCA. cdb: %02x, %02x, %02x, %02x, %02x, %02x, %02x, %02x, %02x, %02x, %02x, %02x\n"
				, cdb.OperationCode, (UCHAR)(cdb.Reserved1 << 5 | cdb.Lun)
				, cdb.RMDBlockNumber[0], cdb.RMDBlockNumber[1], cdb.RMDBlockNumber[2], cdb.RMDBlockNumber[3]
				, cdb.LayerNumber, cdb.Format, cdb.AllocationLength[0], cdb.AllocationLength[1]
				, (UCHAR)(cdb.Reserved3 << 6 | cdb.AGID), cdb.Control);
		}
		else {
			OutputMainChannel(fileDisc, bca, _T("BCA"), 0, 0xc0);
		}
	}
#endif
	if (*pExecType == dvd || *pExecType == xbox) {
		FcloseAndNull(fpPfi);
		FcloseAndNull(fpDmi);
	}
	else if (*pExecType == bd) {
		FcloseAndNull(fpPic);
	}
	return TRUE;
}

// http://www.geocities.co.jp/SiliconValley-SanJose/2771/scsiman.txt
static BOOL ReadCapacity(
	PEXT_ARG pExtArg,
	PDEVICE pDevice
) {
	CDB::_CDB10 cdb = {};
	cdb.OperationCode = SCSIOP_READ_CAPACITY;

	BYTE buf[8] = {};
	BYTE scsiStatus = 0;
	if (!ScsiPassThroughDirect(pExtArg, pDevice, &cdb, CDB10GENERIC_LENGTH,
		&buf, SCSI_XFER_IN, sizeof(buf), &scsiStatus, _T(__FUNCTION__), __LINE__, TRUE)
		|| scsiStatus >= SCSISTAT_CHECK_CONDITION) {
		return FALSE;
	}
	UINT len = MAKEUINT(MAKEWORD(buf[3], buf[2]), MAKEWORD(buf[1], buf[0]));
	OutputDiscLog(
		OUTPUT_DHYPHEN_PLUS_STR("ReadCapacity")
		"\tMax LBA + 1: %u (0x%x)\n", len + 1, len + 1);
	return TRUE;
}

/*
AD 00 FF 02 FD FF FE 00 08 00 xx C0		, This is the well known SS extract commands from the xtreme FW.
*/
static BOOL ExtractSecuritySector(
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	PDISC pDisc,
	LPCTSTR pszFullPath,
	PHASH pHash
) {
	_TCHAR szPath[_MAX_PATH] = {};
	_TCHAR szOutPathSS[_MAX_PATH] = {};
	_TCHAR szFnameAndExtSS[_MAX_FNAME + _MAX_EXT] = {};
	FILE* fp = NULL;

	_tcsncpy(szPath, pszFullPath, SIZE_OF_ARRAY(szPath) - 1);
	if (NULL == (fp = CreateOrOpenFile(szPath, _T("_SS"), szOutPathSS, szFnameAndExtSS, NULL, _T(".bin"), _T("wb"), 0, 0))) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	BYTE lpCmd[CDB12GENERIC_LENGTH] = {};
	lpCmd[0] = 0xad;
	lpCmd[2] = 0xff;
	lpCmd[3] = 0x02;
	lpCmd[4] = 0xfd;
	lpCmd[5] = 0xff;
	lpCmd[6] = 0xfe;
	lpCmd[8] = 0x08;
	lpCmd[11] = 0xc0;
	BYTE cmd[5] = {};
	if (pDisc->SCSI.nAllLength == 3697696 || pDisc->SCSI.nAllLength == 4246304) {
		// http://beta.ivc.no/wiki/index.php/Xbox_360_Hacks#Save_security-sector
		// https://team-xecuter.com/forums/threads/42585-Xtreme-firmware-2-0-for-TS-H943-Xbox-360
		cmd[0] = 0x01;
		cmd[1] = 0x03;
		cmd[2] = 0x05;
		cmd[3] = 0x07;
	}
	BYTE buf[DISC_MAIN_DATA_SIZE] = {};
	BYTE byScsiStatus = 0;
	INT i = 0;
	do {
		lpCmd[10] = cmd[i];
		if (!ScsiPassThroughDirect(pExtArg, pDevice, lpCmd, CDB12GENERIC_LENGTH,
			buf, SCSI_XFER_IN, DISC_MAIN_DATA_SIZE, &byScsiStatus, _T(__FUNCTION__), __LINE__, TRUE)
			|| byScsiStatus >= SCSISTAT_CHECK_CONDITION) {
			return FALSE;
		}
	} while (cmd[++i] != 0);

	BOOL filled = FALSE;
	if (pDisc->SCSI.nAllLength == 3697696) {
		OutputString("Output SSv1 to SS.bin\n");
		// http://redump.org/download/ss_sector_range_1.0e.rar
		//Fix standard SSv1 ss.bin
		buf[552] = 0x01;
		buf[553] = 0x00;
		buf[555] = 0x00;
		buf[556] = 0x00;

		buf[561] = 0x5B;
		buf[562] = 0x00;
		buf[564] = 0x00;
		buf[565] = 0x00;

		buf[570] = 0xB5;
		buf[571] = 0x00;
		buf[573] = 0x00;
		buf[574] = 0x00;

		buf[579] = 0x0f;
		buf[580] = 0x01;
		buf[582] = 0x00;
		buf[583] = 0x00;
	}
	else if (pDisc->SCSI.nAllLength == 4246304) {
		// http://redump.org/download/ss_sector_range_1.0e.rar
		for (INT j = 32; j < 104; j++) {
			if (buf[j] != 0) {
				filled = TRUE;
				break;
			}
		}
		if (filled == FALSE) {
			OutputString("Not Output XGD3 SSv1 to SS.bin\n");
			//Fix XGD3 SSv1 ss.bin
			buf[552] = 0x01;
			buf[553] = 0x00;

			buf[561] = 0x5B;
			buf[562] = 0x00;

			buf[570] = 0xB5;
			buf[571] = 0x00;

			buf[579] = 0x0F;
			buf[580] = 0x01;
		}
		else {
			OutputString("Output XGD3 AP25 to SS.bin\n");
			//Fix XGD3 AP25 ss.bin
			buf[72] = 0x01;
			buf[73] = 0x00;
			buf[75] = 0x01;
			buf[76] = 0x00;

			buf[81] = 0x5B;
			buf[82] = 0x00;
			buf[84] = 0x5B;
			buf[85] = 0x00;

			buf[90] = 0xB5;
			buf[91] = 0x00;
			buf[93] = 0xB5;
			buf[94] = 0x00;

			buf[99] = 0x0F;
			buf[100] = 0x01;
			buf[102] = 0x0F;
			buf[103] = 0x01;
		}
	}
	if (pDisc->SCSI.nAllLength < 4246304 || filled) {
		fwrite(buf, sizeof(BYTE), (size_t)DISC_MAIN_DATA_SIZE, fp);
	}
	CalcHash(pExtArg, &pHash->pHashChunk[pHash->uiIndex], buf, DISC_MAIN_DATA_SIZE);

	_tcsncpy(pHash->pHashChunk[pHash->uiIndex].szFnameAndExt, szFnameAndExtSS, _MAX_FNAME + _MAX_EXT);
	pHash->pHashChunk[pHash->uiIndex].ui64FileSize = DISC_MAIN_DATA_SIZE;
	pHash->uiIndex++;
	FcloseAndNull(fp);

//	if (pDisc->SCSI.nAllLength == 3697696 || pDisc->SCSI.nAllLength == 4246304) {
	if (buf[768] == 0x01) {
		OutputXboxSecuritySector(pDisc, buf);
	}
	else if (0x02 <= buf[768]) {
		OutputXbox360SecuritySector(pDisc, buf);
	}
	return TRUE;
}

/*
FF 08 01 10				, 'Get Feature List' 
						  This command will return a list of the additional features supported by the drive.
						  All values returned are 16 bit values, and the list is terminated with null (0x0000)
						  The two first words of the returned list always reads as 0xA55A 0X5AA5 in order to guarantee
						  that a reply from a drive not supporting this command correctly isn't mistaken for a feature list.
												
						  An example feature list could be:
						  0xA55A, 0x5AA5, 0x0100, 0xF000, 0xF001, 0x0000
														
						  This list would indicate that the drive supports XBOX360 Unlock 1, Lock and Error Skip, as it can be seen 
						  from the values defined below:
*/
static BOOL GetFeatureListForXBox(
	PEXT_ARG pExtArg,
	PDEVICE pDevice
) {
	BYTE lpCmd[CDB10GENERIC_LENGTH] = {};
	lpCmd[0] = 0xff;
	lpCmd[1] = 0x08;
	lpCmd[2] = 0x01;
	lpCmd[3] = 0x10;

#ifdef _WIN32
	_declspec(align(4)) BYTE buf[26] = {};
#else
	__attribute__((aligned(4))) BYTE buf[26] = {};
#endif
	BYTE scsiStatus = 0;
	if (!ScsiPassThroughDirect(pExtArg, pDevice, lpCmd, CDB10GENERIC_LENGTH,
		buf, SCSI_XFER_IN, 26, &scsiStatus, _T(__FUNCTION__), __LINE__, TRUE)
		|| scsiStatus >= SCSISTAT_CHECK_CONDITION) {
		return FALSE;
	}
	OutputDriveLog(OUTPUT_DHYPHEN_PLUS_STR("FeatureList"));
	for (INT i = 0; i < 26; i += 2) {
		WORD list = MAKEWORD(buf[i + 1], buf[i]);
		switch (list) {
		case 0:
			break;
		case 0x100:
			OutputDriveLog("0x%04x : The drive supports the unlock 1 state (xtreme) for Xbox 360\n", list);
			break;
		case 0x101:
			OutputDriveLog("0x%04x : The drive supports the unlock 2 state (wxripper) for Xbox 360\n", list);
			break;
		case 0x120:
			OutputDriveLog("0x%04x : The drive supports the unlock 1 state (xtreme) for Xbox 360\n", list);
			break;
		case 0x121:
			OutputDriveLog("0x%04x : The drive has full challenge response functionality for Xbox 360\n", list);
			break;
		case 0x200:
			OutputDriveLog("0x%04x : The drive supports the unlock 1 state (xtreme) for Xbox\n", list);
			break;
		case 0x201:
			OutputDriveLog("0x%04x : The drive supports the unlock 2 state (wxripper) for Xbox\n", list);
			break;
		case 0x220:
			OutputDriveLog("0x%04x : The drive supports the unlock 1 state (xtreme) for Xbox\n", list);
			break;
		case 0x221:
			OutputDriveLog("0x%04x : The drive has full challenge response functionality for Xbox\n", list);
			break;
		case 0xF000:
			OutputDriveLog("0x%04x : The drive supports the lock (cancel any unlock state) command\n", list);
			break;
		case 0xF001:
			OutputDriveLog("0x%04x : The drive supports error skipping\n", list);
			break;
		default:
			break;
		}
	}
	OutputString("\n");
	return TRUE;
}

/*
FF 08 01 11 xx			, 'Set Lock State'
						  xx=00 - Drive locked (no unlock state)
						  xx=01 - Unlock State 1 (xtreme) enabled
						  xx=02 - Unlock state 2 (wxripper) enabled
*/
BOOL SetLockState(
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	BYTE byState
) {
	BYTE lpCmd[CDB10GENERIC_LENGTH] = {};
	lpCmd[0] = 0xff;
	lpCmd[1] = 0x08;
	lpCmd[2] = 0x01;
	lpCmd[3] = 0x11;
	lpCmd[4] = byState;

	BYTE scsiStatus = 0;
	if (!ScsiPassThroughDirect(pExtArg, pDevice, lpCmd, CDB10GENERIC_LENGTH,
		NULL, SCSI_XFER_NONE, 0, &scsiStatus, _T(__FUNCTION__), __LINE__, TRUE)
		|| scsiStatus >= SCSISTAT_CHECK_CONDITION) {
		return FALSE;
	}
	return TRUE;
}

/*
FF 08 01 15 xx			, 'Set Error Skip State'
						  xx=00 - Error skip is disabled
						  xx=01 - Error skip is enabled
*/
static BOOL SetErrorSkipState(
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	BYTE byState
) {
	BYTE lpCmd[CDB10GENERIC_LENGTH] = {};
	lpCmd[0] = 0xff;
	lpCmd[1] = 0x08;
	lpCmd[2] = 0x01;
	lpCmd[3] = 0x15;
	lpCmd[4] = byState;

	BYTE scsiStatus = 0;
	if (!ScsiPassThroughDirect(pExtArg, pDevice, lpCmd, CDB10GENERIC_LENGTH,
		NULL, SCSI_XFER_NONE, 0, &scsiStatus, _T(__FUNCTION__), __LINE__, TRUE)
		|| scsiStatus >= SCSISTAT_CHECK_CONDITION) {
		return FALSE;
	}
	return TRUE;
}

BOOL ReadXboxDVD(
	PEXEC_TYPE pExecType,
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	PDISC pDisc,
	LPCTSTR pszFullPath,
	INT nStartLBA,
	INT nLastLBA,
	PHASH pHash
) {
	if (!GetFeatureListForXBox(pExtArg, pDevice)) {
		return FALSE;
	}

	if (!SetLockState(pExtArg, pDevice, 0)) {
		return FALSE;
	}
	OutputDiscLog(OUTPUT_DHYPHEN_PLUS_STR("Lock state"));
	if (!ReadCapacity(pExtArg, pDevice)) {
		return FALSE;
	}
	if (!ReadTOC(pExtArg, pExecType, pDevice, pDisc, pszFullPath)) {
		return FALSE;
	}
	if (!ReadDiscStructure(pExecType, pExtArg, pDevice, pDisc, pszFullPath, pHash)) {
		return FALSE;
	}

	if (!SetLockState(pExtArg, pDevice, 2)) {
		return FALSE;
	}
	OutputDiscLog(OUTPUT_DHYPHEN_PLUS_STR("Unlock state 2 (wxripper)"));
	if (!ReadCapacity(pExtArg, pDevice)) {
		return FALSE;
	}
	if (!ReadTOC(pExtArg, pExecType, pDevice, pDisc, pszFullPath)) {
		return FALSE;
	}

	if (!ExtractSecuritySector(pExtArg, pDevice, pDisc, pszFullPath, pHash)) {
		return FALSE;
	}

	if (!SetErrorSkipState(pExtArg, pDevice, 0)) {
		return FALSE;
	}

	// xbox total size
	// dvd partition: layer0 + layer1 + middle zone (startPsn of xbox - startPsn of dvd - layer0)
	// xbox partition: layer0 + layer1 + middle zone (ditto)
	//
	// This func reads as follows
	// layer 0 of dvd [startPsn of dvd (0x30000) to startPsn of xbox (0x60600)] -> 0x30600
	// layer 0 of xbox [startPsn of xbox (0x60600) to the size of toc] -> depend on the disc
	// layer 1 of middle zone
	// layer 1 of dvd
	if (!ReadDVD(pExecType, pExtArg, pDevice, pDisc, pszFullPath, nStartLBA, nLastLBA, pHash)) {
		return FALSE;
	}
	return TRUE;
}

BOOL ReadXboxDVDBySwap(
	PEXEC_TYPE pExecType,
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	PDISC pDisc,
	LPCTSTR pszFullPath,
	PHASH pHash
) {
	if (!ReadDiscStructure(pExecType, pExtArg, pDevice, pDisc, pszFullPath, pHash)) {
		return FALSE;
	}
	
	UINT uiDvdAllLen = pDisc->DVD.uiLayer0SectorLength + pDisc->DVD.uiLayer1SectorLength;
	if (*pExecType == xboxswap) {
		if (pDisc->DVD.uiLayer0SectorLength < XBOX_LAYER_BREAK) {
			OutputErrorString(
				"Short of length of DVD\n"
				"\tYour DVD length: %u\n"
				"\tXbox LayerBreak: %d\n"
				, uiDvdAllLen, XBOX_LAYER_BREAK);
			return FALSE;
		}
		pDisc->DVD.uiXboxSwapOfs = (pDisc->DVD.uiLayer0SectorLength - XBOX_LAYER_BREAK) * 2;
		UINT uiXboxAllLen = XBOX_SIZE + pDisc->DVD.uiXboxSwapOfs;
		if (uiXboxAllLen > uiDvdAllLen) {
			OutputErrorString(
				"Short of length of DVD\n"
				"\t  Your DVD length: %u\n"
				"\tNeeded DVD length: (DVD L0[%u] - Xbox LayerBreak[%d]) * 2 + Xbox Length[%d] = %u\n"
				, uiDvdAllLen, pDisc->DVD.uiLayer0SectorLength, XBOX_LAYER_BREAK, XBOX_SIZE, uiXboxAllLen);
			return FALSE;
		}
	}
	else if (*pExecType == xgd2swap) {
		if (pDisc->DVD.uiLayer0SectorLength < XGD2_LAYER_BREAK) {
			OutputErrorString(
				"Short of length of DVD\n"
				"\tYour DVD length: %u\n"
				"\tXGD2 LayerBreak: %d\n"
				, uiDvdAllLen, XGD2_LAYER_BREAK);
			return FALSE;
		}
		pDisc->DVD.uiXboxSwapOfs = (pDisc->DVD.uiLayer0SectorLength - XGD2_LAYER_BREAK) * 2;
		UINT uiXboxAllLen = (UINT)pExtArg->nAllSectors + pDisc->DVD.uiXboxSwapOfs;
		if (uiXboxAllLen > uiDvdAllLen) {
			OutputErrorString(
				"Short of length of DVD\n"
				"\t  Your DVD length: %u\n"
				"\tNeeded DVD length: (DVD L0[%u] - XGD2 LayerBreak[%d]) * 2 + XGD2 Length[%d] = %u\n"
				, uiDvdAllLen, pDisc->DVD.uiLayer0SectorLength, XGD2_LAYER_BREAK, pExtArg->nAllSectors, uiXboxAllLen);
			return FALSE;
		}
	}
	else if (*pExecType == xgd3swap) {
		if (pDisc->DVD.uiLayer0SectorLength < XGD3_LAYER_BREAK) {
			OutputErrorString(
				"Short of length of DVD\n"
				"\tYour DVD length: %u\n"
				"\tXGD3 LayerBreak: %d\n"
				, uiDvdAllLen, XGD3_LAYER_BREAK);
			return FALSE;
		}
		pDisc->DVD.uiXboxSwapOfs = (pDisc->DVD.uiLayer0SectorLength - XGD3_LAYER_BREAK) * 2;
		UINT uiXboxAllLen = (UINT)pExtArg->nAllSectors + pDisc->DVD.uiXboxSwapOfs;
		if (uiXboxAllLen > uiDvdAllLen) {
			OutputErrorString(
				"Short of length of DVD\n"
				"\t  Your DVD length: %u\n"
				"\tNeeded DVD length: (DVD L0[%u] - XGD3 LayerBreak[%d]) * 2 + XGD3 Length[%d] = %u\n"
				, uiDvdAllLen, pDisc->DVD.uiLayer0SectorLength, XGD3_LAYER_BREAK, pExtArg->nAllSectors, uiXboxAllLen);
			return FALSE;
		}
	}

	for (INT i = 0; pExtArg->uiSecuritySector[i] != 0; i++) {
		if (i < 8) {
			if (pExtArg->uiSecuritySector[i] < 3000000) {
				pDisc->DVD.securitySectorRange[i][0] = pExtArg->uiSecuritySector[i];
				pDisc->DVD.securitySectorRange[i][1] = pExtArg->uiSecuritySector[i] + 4095;
			}
			else {
				pDisc->DVD.securitySectorRange[i][0] = pExtArg->uiSecuritySector[i] + pDisc->DVD.uiXboxSwapOfs;
				pDisc->DVD.securitySectorRange[i][1] = pExtArg->uiSecuritySector[i] + 4095 + pDisc->DVD.uiXboxSwapOfs;
			}
		}
		else {
			pDisc->DVD.securitySectorRange[i][0] = pExtArg->uiSecuritySector[i] + pDisc->DVD.uiXboxSwapOfs;
			pDisc->DVD.securitySectorRange[i][1] = pExtArg->uiSecuritySector[i] + 4095 + pDisc->DVD.uiXboxSwapOfs;
		}
	}
	if (!ReadDVD(pExecType, pExtArg, pDevice, pDisc, pszFullPath, 0, 0, pHash)) {
		return FALSE;
	}
	return TRUE;
}

BOOL ReadSACD(
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	PDISC pDisc,
	LPCTSTR pszFullPath,
	PHASH pHash
) {
	ReadSACDFileSystem(pExtArg, pDevice);

	_TCHAR szFnameAndExt[_MAX_FNAME + _MAX_EXT] = {};
	FILE* fp = CreateOrOpenFile(
		pszFullPath, NULL, NULL, szFnameAndExt, NULL, _T(".iso"), _T("wb"), 0, 0);
	if (!fp) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	BOOL bRet = TRUE;
	LPBYTE pBuf = NULL;
	try {
		if (NULL == (pBuf = (LPBYTE)calloc(
			pDevice->uiMaxTransferLength + pDevice->AlignmentMask, sizeof(BYTE)))) {
			OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
			throw FALSE;
		}
		LPBYTE lpBuf = (LPBYTE)ConvParagraphBoundary(pDevice, pBuf);

		CDB::_READ12 cdb = {};
		cdb.OperationCode = SCSIOP_READ12;
		if (pExtArg->byFua) {
			cdb.ForceUnitAccess = TRUE;
		}
		CalcInit(pExtArg, &pHash->pHashChunk[pHash->uiIndex]);

		FOUR_BYTE transferLen;
		transferLen.AsULong = pDevice->uiMaxTransferLength / DISC_MAIN_DATA_SIZE;
		REVERSE_BYTES(&cdb.TransferLength, &transferLen);

		BYTE byScsiStatus = 0;
		FOUR_BYTE LBA;
		for (LBA.AsULong = 0; LBA.AsULong < (UINT)pDisc->SCSI.nAllLength; LBA.AsULong += transferLen.AsULong) {
			if (transferLen.AsULong > (UINT)(pDisc->SCSI.nAllLength) - LBA.AsULong) {
				transferLen.AsULong = (UINT)(pDisc->SCSI.nAllLength) - LBA.AsULong;
				REVERSE_BYTES(&cdb.TransferLength, &transferLen);
			}

			REVERSE_BYTES(&cdb.LogicalBlock, &LBA);
			if (!ScsiPassThroughDirect(pExtArg, pDevice, &cdb, CDB12GENERIC_LENGTH, lpBuf,
				SCSI_XFER_IN, DISC_MAIN_DATA_SIZE * transferLen.AsULong, &byScsiStatus, _T(__FUNCTION__), __LINE__, TRUE)
				|| byScsiStatus >= SCSISTAT_CHECK_CONDITION) {
					throw FALSE;
			}
			fwrite(lpBuf, sizeof(BYTE), (size_t)DISC_MAIN_DATA_SIZE * transferLen.AsULong, fp);
			CalcHash(pExtArg, &pHash->pHashChunk[pHash->uiIndex], lpBuf, DISC_MAIN_DATA_SIZE * (UINT)transferLen.AsULong);

			_tcsncpy(pHash->pHashChunk[pHash->uiIndex].szFnameAndExt, szFnameAndExt, sizeof(szFnameAndExt));
			pHash->pHashChunk[pHash->uiIndex].ui64FileSize = DISC_MAIN_DATA_SIZE * (UINT64)pDisc->SCSI.nAllLength;
			OutputString("\rCreating iso(LBA) %8u/%8d", (UINT)LBA.AsULong + (UINT)transferLen.AsULong, pDisc->SCSI.nAllLength);
		}
		OutputString("\n");
	}
	catch (BOOL ret) {
		bRet = ret;
	}
	FreeAndNull(pBuf);
	FcloseAndNull(fp);
	return bRet;
}
