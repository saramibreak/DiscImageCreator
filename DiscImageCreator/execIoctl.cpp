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
#include "execIoctl.h"
#include "execScsiCmd.h"
#include "get.h"
#include "output.h"
#include "outputIoctlLog.h"
#include "outputFileSystem.h"

#if defined(__linux__)
#include <sys/sysmacros.h>
#endif
#if !defined(_WIN32)
// Well-known PC floppy formats. Windows fills the C/H/S fields of DISK_GEOMETRY
// from the driver; Linux and macOS only expose the total size and sector size, so
// map the common sizes back to a realistic C/H/S
// purely so the logged geometry matches Windows. The dump itself relies only on
// the total size and sector size (see ReadDisk/Read10), never on C/H/S.
static const struct {
	DWORD64 u64Size;
	MEDIA_TYPE mediaType;
	UINT Cylinders;
	UINT TracksPerCylinder;
	UINT SectorsPerTrack;
} s_FloppyGeometry[] = {
	{ 1474560, F3_1Pt44_512, 80, 2, 18 }, // 3.5"  1.44MB
	{ 2949120, F3_2Pt88_512, 80, 2, 36 }, // 3.5"  2.88MB
	{  737280, F3_720_512,   80, 2,  9 }, // 3.5"  720KB
	{ 1228800, F5_1Pt2_512,  80, 2, 15 }, // 5.25" 1.2MB
	{  368640, F5_360_512,   40, 2,  9 }, // 5.25" 360KB
	{  327680, F5_320_512,   40, 2,  8 }, // 5.25" 320KB
	{  184320, F5_180_512,   40, 1,  9 }, // 5.25" 180KB
	{  163840, F5_160_512,   40, 1,  8 }, // 5.25" 160KB
};

static void SetDiskGeometryForUnix(
	DWORD64 u64DiskSize,
	UINT uiSectorSize,
	PDISK_GEOMETRY pGeom
) {
	pGeom->BytesPerSector = uiSectorSize;
	for (size_t i = 0; i < SIZE_OF_ARRAY(s_FloppyGeometry); i++) {
		if (s_FloppyGeometry[i].u64Size == u64DiskSize) {
			pGeom->MediaType = s_FloppyGeometry[i].mediaType;
			pGeom->Cylinders.QuadPart = s_FloppyGeometry[i].Cylinders;
			pGeom->TracksPerCylinder = s_FloppyGeometry[i].TracksPerCylinder;
			pGeom->SectorsPerTrack = s_FloppyGeometry[i].SectorsPerTrack;
			return;
		}
	}
	// Unknown medium: describe it as a single long track so that
	// Cylinders * TracksPerCylinder * SectorsPerTrack * BytesPerSector still
	// equals the true size.
	pGeom->MediaType = RemovableMedia;
	pGeom->TracksPerCylinder = 1;
	pGeom->SectorsPerTrack = 1;
	pGeom->Cylinders.QuadPart =
		uiSectorSize ? (LONGLONG)(u64DiskSize / uiSectorSize) : 0;
}

// Windows reports floppy/disk geometry through IOCTL_DISK_GET_DRIVE_GEOMETRY(_EX),
// which has no direct Linux equivalent. Use the generic block-device ioctls
// instead: BLKGETSIZE64 returns the medium size in bytes and BLKSSZGET the
// logical sector size. Those two values are all the dump needs. On macOS,
// DKIOCGETBLOCKCOUNT returns the number of sectors instead of the size.
static BOOL GetDiskSizeForUnix(
	PDEVICE pDevice,
	PDISC pDisc,
	PDWORD64 pDiskSize
) {
#if defined(__APPLE__) && defined(__MACH__)
	UINT uiSectorSize = 0;
	DWORD64 u64SectorCnt = 0;
	if (ioctl(pDevice->hDisk, DKIOCGETBLOCKSIZE, &uiSectorSize) == -1 || uiSectorSize == 0 ||
		ioctl(pDevice->hDisk, DKIOCGETBLOCKCOUNT, &u64SectorCnt) == -1) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	*pDiskSize = u64SectorCnt * uiSectorSize;
	pDisc->uiBytesPerSector = uiSectorSize;
#else
	if (ioctl(pDevice->hDevice, BLKGETSIZE64, pDiskSize) == -1) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	INT nSectorSize = 0;
	if (ioctl(pDevice->hDevice, BLKSSZGET, &nSectorSize) == -1 || nSectorSize <= 0) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	pDisc->uiBytesPerSector = (UINT)nSectorSize;
#endif
	return TRUE;
}
#endif

#if defined(__APPLE__) && defined(__MACH__)
// GetHandle only finds drives which can burn discs, so fd and disk read "/dev/rdisk4" instead
BOOL GetDiskHandle(
	PDEVICE pDevice
) {
	LPCSTR pszName = strrchr(pDevice->drivepath, '/');
	pszName = pszName ? pszName + 1 : pDevice->drivepath;
	if (*pszName == 'r') {
		pszName++;
	}
	if (strncmp(pszName, "disk", 4) != 0 || !isdigit((unsigned char)pszName[4]) ||
		pszName[strspn(pszName, "disk0123456789")] != '\0') {
		OutputErrorString("Not found the disk: %s\n", pDevice->drivepath);
		return FALSE;
	}
	// A handle which is opened before unmounting can become invalid
	_TCHAR szBuf[_MAX_PATH] = {};
	(void)_sntprintf(szBuf, SIZE_OF_ARRAY(szBuf), _T("diskutil unmountDisk %s > /dev/null"), pszName);
	if (system(szBuf) != 0) {
		OutputErrorString("Failed to unmount %s\n", pszName);
		return FALSE;
	}
	(void)_sntprintf(szBuf, SIZE_OF_ARRAY(szBuf), _T("/dev/r%s"), pszName);
	pDevice->hDisk = open(szBuf, O_RDONLY);
	if (pDevice->hDisk == -1) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	return TRUE;
}
#endif

// ref: http://www.ioctls.net/
static BOOL DiskGetMediaTypes(
	PDEVICE pDevice,
	PDISC pDisc,
	PDWORD64 pDiskSize
) {
#if defined(_WIN32)
	DISK_GEOMETRY geom[20] = {};
	DWORD dwReturned = 0;
	BOOL bRet = DeviceIoControl(pDevice->hDevice,
		IOCTL_DISK_GET_MEDIA_TYPES, NULL, 0, &geom, sizeof(geom), &dwReturned, 0);
	if (bRet) {
		OutputDiscLog(
			OUTPUT_DHYPHEN_PLUS_STR("DISK_GEOMETRY")
			"SupportedMediaType\n");
		OutputDiskGeometry(geom, dwReturned / sizeof(DISK_GEOMETRY));
	}
	else {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
	}
	bRet = DeviceIoControl(pDevice->hDevice, IOCTL_DISK_GET_DRIVE_GEOMETRY,
		NULL, 0, &geom, sizeof(DISK_GEOMETRY), &dwReturned, 0);
	if (bRet) {
		OutputDiscLog("CurrentMediaType\n");
		OutputDiskGeometry(geom, 1);
		*pDiskSize = (UINT64)geom[0].Cylinders.QuadPart *
			geom[0].TracksPerCylinder * geom[0].SectorsPerTrack * geom[0].BytesPerSector;
		pDisc->uiBytesPerSector = geom[0].BytesPerSector;
	}
	return bRet;
#else
	if (!GetDiskSizeForUnix(pDevice, pDisc, pDiskSize)) {
		return FALSE;
	}
	DISK_GEOMETRY geom = {};
	SetDiskGeometryForUnix(*pDiskSize, pDisc->uiBytesPerSector, &geom);
	OutputDiscLog(
		OUTPUT_DHYPHEN_PLUS_STR("DISK_GEOMETRY")
		"CurrentMediaType\n");
	OutputDiskGeometry(&geom, 1);
	return TRUE;
#endif
}

static BOOL StorageGetMediaTypesEx(
	PDEVICE pDevice,
	PDISC pDisc,
	PDWORD64 pDiskSize
) {
#if defined(_WIN32)
	GET_MEDIA_TYPES mediaTypes = {};
	DWORD dwReturned = 0;
	BOOL bRet = DeviceIoControl(pDevice->hDevice,
		IOCTL_STORAGE_GET_MEDIA_TYPES_EX, NULL, 0, &mediaTypes, sizeof(mediaTypes), &dwReturned, 0);
	if (bRet) {
		OutputRemovableDiskInfo(&mediaTypes);
	}
	else {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
	}

	size_t geomSize = sizeof(DISK_GEOMETRY_EX) + sizeof(DISK_PARTITION_INFO) + sizeof(DISK_DETECTION_INFO);
	PDISK_GEOMETRY_EX pGeom = static_cast<PDISK_GEOMETRY_EX>(calloc(1, geomSize));
	if (!pGeom) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	bRet = DeviceIoControl(pDevice->hDevice, IOCTL_DISK_GET_DRIVE_GEOMETRY_EX,
		NULL, 0, pGeom, (DWORD)geomSize, &dwReturned, 0);
	if (bRet) {
		OutputDiskGeometryEx(pGeom);
		*pDiskSize = (DWORD64)pGeom->DiskSize.QuadPart;
		pDisc->uiBytesPerSector = pGeom->Geometry.BytesPerSector;
	}
	FreeAndNull(pGeom);
	return bRet;
#elif defined(__linux__)
	// SG_IO always reads from the start of the disk, even if a partition or a logical volume is opened
	struct stat st = {};
	_TCHAR szDevice[_MAX_PATH] = {};
	if (fstat(pDevice->hDevice, &st) == -1) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	(void)_sntprintf(szDevice, SIZE_OF_ARRAY(szDevice), _T("/sys/dev/block/%u:%u/device"), major(st.st_rdev), minor(st.st_rdev));
	if (!PathFileExists(szDevice)) {
		OutputErrorString("%s isn't a whole disk. Please specify the whole disk\n", pDevice->drivepath);
		SetLastError(EINVAL);
		return FALSE;
	}
	if (!GetDiskSizeForLinux(pDevice, pDisc, pDiskSize)) {
		return FALSE;
	}
	OutputDiscLog(
		OUTPUT_DHYPHEN_PLUS_STR("DISK_GEOMETRY_EX")
		"\t            DiskSize: %llu (Bytes)\n", *pDiskSize);
	return TRUE;
#else
#if defined(__linux__)
	// SG_IO always reads from the start of the disk, even if a partition or a logical volume is opened
	struct stat st = {};
	_TCHAR szDevice[_MAX_PATH] = {};
	if (fstat(pDevice->hDevice, &st) == -1) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	(void)_sntprintf(szDevice, SIZE_OF_ARRAY(szDevice), _T("/sys/dev/block/%u:%u/device"), major(st.st_rdev), minor(st.st_rdev));
	CONST BOOL bWholeDisk = PathFileExists(szDevice);
#else
	// "disk4s1" is a partition of "disk4"
	LPCSTR pszName = strrchr(pDevice->drivepath, '/');
	CONST BOOL bWholeDisk = strchr(strstr(pszName ? pszName : pDevice->drivepath, "disk") + 4, 's') == NULL;
#endif
	if (!bWholeDisk) {
		OutputErrorString("%s isn't a whole disk. Please specify the whole disk\n", pDevice->drivepath);
		SetLastError(EINVAL);
		return FALSE;
	}
	if (!GetDiskSizeForUnix(pDevice, pDisc, pDiskSize)) {
		return FALSE;
	}
	OutputDiscLog(
		OUTPUT_DHYPHEN_PLUS_STR("DISK_GEOMETRY_EX")
		"\t            DiskSize: %llu (Bytes)\n", *pDiskSize);
	return TRUE;
#endif
}

#if defined(__APPLE__) && defined(__MACH__)
#define DISK_HANDLE(pDevice)	((pDevice)->hDisk)
#else
#define DISK_HANDLE(pDevice)	((pDevice)->hDevice)
#endif

// In a damaged file system, many directories can use the same cluster, and a directory can contain itself
static BOOL IsUnreadCluster(
	PREAD_CLUSTERS pRead,
	UINT uiCluster
) {
	for (size_t i = 0; i < pRead->uiCnt; i++) {
		if (pRead->pCluster[i] == uiCluster) {
			return FALSE;
		}
	}
	if (pRead->uiCnt == pRead->uiMax) {
		CONST size_t uiMax = pRead->uiMax + 1024;
		LPUINT pNew = (LPUINT)realloc(pRead->pCluster, uiMax * sizeof(UINT));
		if (!pNew) {
			OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
			return FALSE;
		}
		pRead->pCluster = pNew;
		pRead->uiMax = uiMax;
	}
	pRead->pCluster[pRead->uiCnt++] = uiCluster;
	return TRUE;
}

static BOOL ReadFileSystemSector(
	PDEVICE pDevice,
	UINT64 ui64Sector,
	LPBYTE lpBuf,
	UINT uiBytesPerSector,
	UINT uiReadSize
) {
	LARGE_INTEGER seekPos;
	seekPos.QuadPart = (LONGLONG)(ui64Sector * uiBytesPerSector);
	DWORD dwBytesRead = 0;
	if (!SetFilePointerEx(DISK_HANDLE(pDevice), seekPos, NULL, FILE_BEGIN) ||
		!ReadFile(DISK_HANDLE(pDevice), lpBuf, uiReadSize, &dwBytesRead, 0)) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	if (uiReadSize != dwBytesRead) {
		OutputErrorString(
			"Read size is different. NumberOfBytesToRead: %u, NumberOfBytesRead: %lu\n"
			, uiReadSize, dwBytesRead);
		return FALSE;
	}
	return TRUE;
}

// Return 0 if the file allocation table can't be read
static UINT GetNextCluster(
	PDEVICE pDevice,
	UINT uiBytesPerSector,
	UINT uiFatStartSector,
	UINT uiFatBits,
	UINT uiCluster
) {
	CONST UINT64 ui64Pos = (UINT64)uiCluster * uiFatBits / 8;
	CONST UINT uiOfs = (UINT)(ui64Pos % uiBytesPerSector);
	// An entry of FAT12 can be in two sectors
	CONST UINT uiReadSize = uiOfs + 1 == uiBytesPerSector ? uiBytesPerSector * 2 : uiBytesPerSector;
	LPBYTE lpBuf = (LPBYTE)calloc(uiReadSize, sizeof(BYTE));
	if (!lpBuf) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return 0;
	}
	UINT uiNext = 0;
	if (ReadFileSystemSector(pDevice, uiFatStartSector + ui64Pos / uiBytesPerSector, lpBuf, uiBytesPerSector, uiReadSize)) {
		uiNext = MAKEWORD(lpBuf[uiOfs], lpBuf[uiOfs + 1]);
		if (uiFatBits == 12) {
			uiNext = (uiCluster & 1) ? uiNext >> 4 : uiNext & 0xfff;
		}
		else if (uiFatBits == 32) {
			uiNext = MAKEUINT(uiNext, MAKEWORD(lpBuf[uiOfs + 2], lpBuf[uiOfs + 3]));
		}
	}
	FreeAndNull(lpBuf);
	return uiNext;
}

// Return NULL if nothing can be read. The root directory of FAT12 and FAT16 isn't in a cluster (uiCluster = 0)
static LPBYTE ReadFATDirectory(
	PDEVICE pDevice,
	UINT uiBytesPerSector,
	PFAT pFat,
	UINT uiCluster,
	LPUINT pSize
) {
	LPBYTE lpBuf = NULL;
	BOOL bEnd = FALSE;
	UINT64 ui64Sector = pFat->RootDirStartSector;
	UINT uiSectorNum = uiCluster == 0 ? pFat->DataStartSector - pFat->RootDirStartSector : 0;
	*pSize = 0;

	while (!bEnd && *pSize < FAT_MAX_DIRECTORY_SIZE) {
		if (uiSectorNum == 0) {
			// 0 and 1 aren't valid, too
			if (pFat->CountofClusters <= uiCluster - 2 ||
				!IsUnreadCluster(&pFat->readClusters, uiCluster)) {
				break;
			}
			ui64Sector = pFat->DataStartSector + (UINT64)(uiCluster - 2) * pFat->SecPerClus;
			uiSectorNum = pFat->SecPerClus;
		}
		LPBYTE pNew = (LPBYTE)realloc(lpBuf, *pSize + uiBytesPerSector);
		if (!pNew) {
			OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
			break;
		}
		lpBuf = pNew;
		if (!ReadFileSystemSector(pDevice, ui64Sector, lpBuf + *pSize, uiBytesPerSector, uiBytesPerSector)) {
			break;
		}
		// The first unused entry is the end of the directory
		for (UINT i = 0; i < uiBytesPerSector && !bEnd; i += 32) {
			bEnd = lpBuf[*pSize + i] == 0;
		}
		*pSize += uiBytesPerSector;
		ui64Sector++;
		if (--uiSectorNum == 0 && uiCluster != 0 && !bEnd) {
			uiCluster = GetNextCluster(pDevice, uiBytesPerSector, pFat->FatStartSector, pFat->uiFatBits, uiCluster) & 0x0fffffff;
		}
	}
	return lpBuf;
}

#if defined(__APPLE__) && defined(__MACH__)
static BOOL ReadDiskSectors(
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	PDISC pDisc,
	LPCTSTR szFnameAndExt,
	LPBYTE lpBuf,
	UINT uiBlkSize,
	FILE* fp,
	PHASH pHash
) {
	UINT uiTransferLen = pDevice->uiMaxTransferLength / pDisc->uiBytesPerSector;
	CalcInit(pExtArg, &pHash->pHashChunk[pHash->uiIndex]);

	for (UINT uiLBA = 0; uiLBA < uiBlkSize; uiLBA += uiTransferLen) {
		uiTransferLen = min(uiTransferLen, uiBlkSize - uiLBA);
		if (!ReadFileSystemSector(pDevice, uiLBA, lpBuf, pDisc->uiBytesPerSector, pDisc->uiBytesPerSector * uiTransferLen)) {
			OutputErrorString("LBA %u: read error\n", uiLBA);
			return FALSE;
		}
		WriteBufWithCalc(pExtArg, lpBuf, pDisc->uiBytesPerSector, uiTransferLen, fp, pHash);
		OutputString("\rCreating bin (Block) %u/%u", uiLBA + uiTransferLen, uiBlkSize);
	}
	_tcsncpy(pHash->pHashChunk[pHash->uiIndex].szFnameAndExt, szFnameAndExt, SIZE_OF_ARRAY(pHash->pHashChunk[pHash->uiIndex].szFnameAndExt));
	pHash->pHashChunk[pHash->uiIndex].ui64FileSize = (UINT64)uiBlkSize * pDisc->uiBytesPerSector;
	OutputString("\n");
	return TRUE;
}
#else
static BOOL Read10(
	PEXT_ARG pExtArg, 
	PDEVICE pDevice,
	PDISC pDisc,
	LPCTSTR szFnameAndExt,
	LPBYTE lpBuf,
	UINT uiBlkSize,
	FILE* fp,
	PHASH pHash
) {
	CDB::_CDB10 cdb = {};
	cdb.OperationCode = SCSIOP_READ;
	UINT uiTransferLen = pDevice->uiMaxTransferLength / pDisc->uiBytesPerSector;
	if (uiTransferLen > 0xffff) {
		uiTransferLen = 0xffff;
	}
	cdb.TransferBlocksMsb = (UCHAR)(uiTransferLen >> 8);
	cdb.TransferBlocksLsb = (UCHAR)uiTransferLen;

	BYTE byScsiStatus = 0;
	CalcInit(pExtArg, &pHash->pHashChunk[pHash->uiIndex]);

	for (UINT uiLBA = 0; uiLBA < uiBlkSize; uiLBA += uiTransferLen) {
		if (uiTransferLen > uiBlkSize - uiLBA) {
			uiTransferLen = uiBlkSize - uiLBA;
			cdb.TransferBlocksMsb = (UCHAR)(uiTransferLen >> 8);
			cdb.TransferBlocksLsb = (UCHAR)uiTransferLen;
		}
		cdb.LogicalBlockByte0 = (UCHAR)(uiLBA >> 24);
		cdb.LogicalBlockByte1 = (UCHAR)(uiLBA >> 16);
		cdb.LogicalBlockByte2 = (UCHAR)(uiLBA >> 8);
		cdb.LogicalBlockByte3 = (UCHAR)uiLBA;
		if (!ScsiPassThroughDirect(NULL, pDevice, &cdb, CDB10GENERIC_LENGTH, lpBuf,
			SCSI_XFER_IN, pDisc->uiBytesPerSector * uiTransferLen, &byScsiStatus, _T(__FUNCTION__), __LINE__, TRUE)
			|| byScsiStatus >= SCSISTAT_CHECK_CONDITION) {
			if (GetLastError() == 87) {
				OutputString("Change the transfer length: %u -> ", uiTransferLen);
				uiTransferLen--;
				OutputString("%u\n", uiTransferLen);
				cdb.TransferBlocksMsb = (UCHAR)(uiTransferLen >> 8);
				cdb.TransferBlocksLsb = (UCHAR)uiTransferLen;
				uiLBA -= uiTransferLen;
				continue;
			}
			return FALSE;
		}
		WriteBufWithCalc(pExtArg, lpBuf, pDisc->uiBytesPerSector, uiTransferLen, fp, pHash);
		if (ferror(fp)) {
			OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
			return FALSE;
		}
		OutputString("\rCreating bin (Block) %u/%u", uiLBA + uiTransferLen, uiBlkSize);
	}
	_tcsncpy(pHash->pHashChunk[pHash->uiIndex].szFnameAndExt, szFnameAndExt, SIZE_OF_ARRAY(pHash->pHashChunk[pHash->uiIndex].szFnameAndExt));
	pHash->pHashChunk[pHash->uiIndex].ui64FileSize = (UINT64)uiBlkSize * pDisc->uiBytesPerSector;
	OutputString("\n");
	return TRUE;
}
#endif

static BOOL ReadFATDirectoryRecord(
	PDEVICE pDevice,
	UINT uiBytesPerSector,
	PFAT pFat,
	UINT uiCluster,
	_TCHAR* pTab
) {
	UINT uiSize = 0;
	LPBYTE lpBuf = ReadFATDirectory(pDevice, uiBytesPerSector, pFat, uiCluster, &uiSize);
	if (!lpBuf) {
		return FALSE;
	}

	for (UINT i = 0; i < uiSize && lpBuf[i] != 0; i += 32) {
		if (lpBuf[i] == 0xe5) {
			OutputVolDescLog("%sDeleted Entry\n", &pTab[0]);
		}
		else if ((lpBuf[11 + i] & 0x0f) == 0x0f) {
			OutputFsFATLDirEntry(lpBuf, uiSize, &i, pTab);
		}
		else {
			OutputFsFATDirEntry(lpBuf, i, pTab);

			// OS/2 uses the high word for the extended attributes on FAT12 and FAT16
			CONST WORD FstClusHI = (WORD)(pFat->uiFatBits == 32 ? MAKEWORD(lpBuf[20 + i], lpBuf[21 + i]) : 0);
			CONST UINT FstClus = MAKEUINT(MAKEWORD(lpBuf[26 + i], lpBuf[27 + i]), FstClusHI);
			if (FstClus != 0 && (lpBuf[11 + i] & 0x10) == 0x10 && lpBuf[i] != '.') {
				CONST size_t idx = _tcslen(&pTab[0]);
				// szTab is full
				if (idx < 255) {
					pTab[idx] = '\t';
					OutputVolDescLog("%s", &pTab[0]);
					OutputVolDescWithLBALog1("DirectoryEntry", (INT)(pFat->DataStartSector + (FstClus - 2) * pFat->SecPerClus));
					ReadFATDirectoryRecord(pDevice, uiBytesPerSector, pFat, FstClus, pTab);
					pTab[idx] = 0;
				}
			}
		}
	}
	FreeAndNull(lpBuf);
	return TRUE;
}

// The clusters are in the file allocation table if ui64DirectorySize is 0, otherwise they are contiguous
static BOOL ReadExFATDirectoryEntry(
	PDEVICE pDevice,
	UINT uiBytesPerSector,
	PEXFAT pExFat,
	UINT uiCluster,
	UINT64 ui64DirectorySize,
	_TCHAR* pTab
) {
	LPBYTE lpBuf = (LPBYTE)calloc(uiBytesPerSector, sizeof(BYTE));
	if (!lpBuf) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	CONST UINT64 ui64ClusterSize = (UINT64)pExFat->SectorsPerClusterShift * uiBytesPerSector;
	BOOL bEof = FALSE;
	BOOL bName1st = FALSE;
	INT NameLength = 0;
	WORD attr = 0;
	UINT FirstCluster = 0;
	UINT64 ui64ContiguousSize = 0;

	while (!bEof && ui64ClusterSize != 0 && uiCluster - 2 < pExFat->ClusterCount &&
		IsUnreadCluster(&pExFat->readClusters, uiCluster)) {
		for (UINT uiCnt = 0; uiCnt < pExFat->SectorsPerClusterShift && !bEof; uiCnt++) {
			CONST UINT64 ui64Sector = pExFat->ClusterHeapOffset + (UINT64)(uiCluster - 2) * pExFat->SectorsPerClusterShift + uiCnt;
			if (!ReadFileSystemSector(pDevice, ui64Sector, lpBuf, uiBytesPerSector, uiBytesPerSector)) {
				bEof = TRUE;
				break;
			}
			OutputMainChannel(fileMainInfo, lpBuf, _T("exFAT Directory Entry"), (INT)ui64Sector, uiBytesPerSector);
			CONST INT nEntryCnt = (INT)(uiBytesPerSector / 32U);

			for (INT i = 0; i < nEntryCnt; i++) {
				CONST BYTE entry = lpBuf[(size_t)i * 32];
				if (entry == 0) {
					bEof = TRUE;
					break;
				}
				else if (1 <= entry && entry <= 0x7f) {
					continue;
				}
				else if (entry == 0x81) {
					OutputFsExFATDirectoryEntry0x81(lpBuf, i, pTab);
				}
				else if (entry == 0x82) {
					OutputFsExFATDirectoryEntry0x82(lpBuf, i, pTab);
				}
				else if (entry == 0x83) {
					OutputFsExFATDirectoryEntry0x83(lpBuf, i, pTab);
				}
				else if (entry == 0x85) {
					attr = MAKEWORD(lpBuf[i * 32 + 4], lpBuf[i * 32 + 5]);
					OutputFsExFATDirectoryEntry0x85(lpBuf, attr, i, pTab);
				}
				else if (entry == 0xa0) {
					OutputFsExFATDirectoryEntry0xa0(lpBuf, i, pTab);
				}
				else if (entry == 0xc0) {
					NameLength = lpBuf[i * 32 + 3];
					FirstCluster = MAKEUINT(MAKEWORD(lpBuf[i * 32 + 20], lpBuf[i * 32 + 21]), MAKEWORD(lpBuf[i * 32 + 22], lpBuf[i * 32 + 23]));
					// NoFatChain: The clusters are contiguous and aren't in the file allocation table
					ui64ContiguousSize = (lpBuf[i * 32 + 1] & 0x02) == 0 ? 0 :
						MAKEUINT64(MAKEUINT(MAKEWORD(lpBuf[i * 32 + 24], lpBuf[i * 32 + 25]), MAKEWORD(lpBuf[i * 32 + 26], lpBuf[i * 32 + 27]))
							, MAKEUINT(MAKEWORD(lpBuf[i * 32 + 28], lpBuf[i * 32 + 29]), MAKEWORD(lpBuf[i * 32 + 30], lpBuf[i * 32 + 31])));
					OutputFsExFATDirectoryEntry0xc0(lpBuf, NameLength, FirstCluster, i, pTab);
					bName1st = TRUE;
				}
				else if (entry == 0xc1) {
					OutputFsExFATDirectoryEntry0xc1(lpBuf, &bName1st, i, pTab);
					if (NameLength <= 15) {
						OutputVolDescLog("\n");
						if ((attr & 0x10) == 0x10) {
							CONST size_t idx = _tcslen(&pTab[0]);
							// szTab is full
							if (idx < 255) {
								pTab[idx] = '\t';
								ReadExFATDirectoryEntry(pDevice, uiBytesPerSector, pExFat, FirstCluster, ui64ContiguousSize, pTab);
								pTab[idx] = 0;
							}
						}
					}
					else {
						NameLength -= 15;
					}
				}
				else {
					OutputVolDescLog(
						"%sOther Entry\n"
						"%s\t                EntryType: %02x\n"
						, &pTab[0], &pTab[0], entry
					);
				}
			}
		}
		if (ui64DirectorySize == 0) {
			uiCluster = GetNextCluster(pDevice, uiBytesPerSector, pExFat->FatOffset, 32, uiCluster);
		}
		else if (ui64DirectorySize > ui64ClusterSize) {
			ui64DirectorySize -= ui64ClusterSize;
			uiCluster++;
		}
		else {
			break;
		}
	}
	FreeAndNull(lpBuf);
	return TRUE;
}

static BOOL ReadFileSystem(
	PDEVICE pDevice,
	PDISC pDisc,
	LPBYTE lpBuf
) {
	DWORD dwBytesRead = 0;
	BOOL bHfs = FALSE;
	BOOL bSeeked = FALSE;
	UINT uiFirstPartition = 0;
	CONST BOOL bRet = ReadFile(DISK_HANDLE(pDevice), lpBuf, pDisc->uiBytesPerSector, &dwBytesRead, 0);
	if (bRet) {
		if (pDisc->uiBytesPerSector == dwBytesRead) {
			if (IsFat(lpBuf)) {
				_TCHAR szTab[256] = {};
				if (IsExFat(lpBuf)) {
					EXFAT exFat = { 0, 1, 0, 0, 0, 0, {} };
					OutputFsExFAT(lpBuf, &exFat);

					szTab[0] = _T('\t');
					OutputVolDescLog("%s", szTab);
					OutputVolDescWithLBALog1("exFAT DirectoryEntry", (INT)exFat.DirStartSector);
					ReadExFATDirectoryEntry(pDevice, pDisc->uiBytesPerSector, &exFat, exFat.RootDirCluster, 0, szTab);
					FreeAndNull(exFat.readClusters.pCluster);
				}
				else {
					FAT fat = {};
					OutputFsFileAllocationTable(lpBuf, &fat);
					szTab[0] = _T('\t');
					OutputVolDescLog("%s", szTab);
					// The root directory of FAT32 is in a cluster
					OutputVolDescWithLBALog1("FAT DirectoryEntry", (INT)(fat.RootDirCluster == 0 ?
						fat.RootDirStartSector : fat.DataStartSector + (fat.RootDirCluster - 2) * fat.SecPerClus));
					ReadFATDirectoryRecord(pDevice, pDisc->uiBytesPerSector, &fat, fat.RootDirCluster, szTab);
					FreeAndNull(fat.readClusters.pCluster);
				}
			}
			else if (IsDriverDescriptorRecord(lpBuf)) {
				OutputFsDriveDescriptorRecord(lpBuf);
				while (ReadFile(DISK_HANDLE(pDevice), lpBuf, pDisc->uiBytesPerSector, &dwBytesRead, 0)) {
					if (pDisc->uiBytesPerSector == dwBytesRead) {
						if (IsApplePartionMap(lpBuf)) {
							OutputFsPartitionMap(lpBuf, &bHfs);
							if (bHfs && uiFirstPartition == 0) {
								uiFirstPartition = MAKEUINT(MAKEWORD(lpBuf[11], lpBuf[10]), MAKEWORD(lpBuf[9], lpBuf[8]));
							}
						}
						else if (IsValidMacDataHeader(lpBuf)) {
							UINT uiCatalogFileSize = 0;
							OutputFsMasterDirectoryBlocks(lpBuf, (INT)uiFirstPartition, &uiCatalogFileSize);
							break;
						}
						else {
							// A damaged partition can start before the partition map
							if (bHfs && !bSeeked) {
								LARGE_INTEGER seekPos;
								seekPos.QuadPart = (LONGLONG)uiFirstPartition * pDisc->uiBytesPerSector;
								if (!SetFilePointerEx(DISK_HANDLE(pDevice), seekPos, NULL, FILE_BEGIN)) {
									OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
									break;
								}
								bSeeked = TRUE;
							}
						}
					}
					else {
						break;
					}
				}
			}
		}
		else {
			OutputErrorString(
				"Read size is different. NumberOfBytesToRead: %u, NumberOfBytesRead: %lu\n"
				, pDisc->uiBytesPerSector, dwBytesRead);
		}
	}
	else {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
	}
	SetFilePointer(DISK_HANDLE(pDevice), 0, NULL, FILE_BEGIN);
	return bRet;
}

BOOL ReadDisk(
	PEXEC_TYPE pExecType,
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	PDISC pDisc,
	LPCTSTR pszPath,
	PHASH pHash
) {
	_TCHAR szFnameAndExt[_MAX_FNAME + _MAX_EXT] = {};
	FILE* fp = CreateOrOpenFile(
		pszPath, NULL, NULL, szFnameAndExt, NULL, _T(".bin"), _T("wb"), 0, 0);
	if (!fp) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	BOOL bRet = FALSE;
	DWORD64 dwDiskSize = 0;
	if (*pExecType == fd) {
		bRet = DiskGetMediaTypes(pDevice, pDisc, &dwDiskSize);
	}
	else if (*pExecType == disk) {
		bRet = StorageGetMediaTypesEx(pDevice, pDisc, &dwDiskSize);
	}
	if (bRet && dwDiskSize == 0) {
		OutputErrorString("The size of this disk is 0\n");
		bRet = FALSE;
	}
	else if (bRet && dwDiskSize / pDisc->uiBytesPerSector > UINT_MAX) {
		OutputErrorString("This disk has too many sectors (2^32 or more)\n");
		bRet = FALSE;
	}
	else if (bRet) {
		UINT uiBlkSize = (UINT)(dwDiskSize / pDisc->uiBytesPerSector);
		OutputString(
			"DiskSize: %llu bytes, BytesPerSector: %u, BlockSize: %u\n"
			, dwDiskSize, pDisc->uiBytesPerSector, uiBlkSize);

		size_t stReadSize = 0;
		if (*pExecType == disk) {
			stReadSize = pDevice->uiMaxTransferLength;
		}
		else {
			if (dwDiskSize > SIZE_MAX) {
				FcloseAndNull(fp);
				return FALSE;
			}
			stReadSize = (size_t)dwDiskSize;
		}
		LPBYTE lpBuf = (LPBYTE)calloc(stReadSize, sizeof(BYTE));
		if (!lpBuf) {
			FcloseAndNull(fp);
			OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
			return FALSE;
		}
#ifndef _WIN32
		// The first sector of a whole disk is usually a partition table, not a file system
		if (*pExecType == fd)
#endif
		ReadFileSystem(pDevice, pDisc, lpBuf);
		FlushLog();

#if defined(__APPLE__) && defined(__MACH__)
		bRet = ReadDiskSectors(pExtArg, pDevice, pDisc, szFnameAndExt, lpBuf, uiBlkSize, fp, pHash);
#else
		bRet = Read10(pExtArg, pDevice, pDisc, szFnameAndExt, lpBuf, uiBlkSize, fp, pHash);
#endif
		FreeAndNull(lpBuf);
	}
	else {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
	}
	FcloseAndNull(fp);
	return bRet;
}

BOOL DVDGetRegion(
	PDEVICE pDevice
) {
	DVD_REGION dvdRegion = {};
#if defined(_WIN32)
	DWORD dwReturned = 0;
	BOOL bRet = DeviceIoControl(pDevice->hDevice,
		IOCTL_DVD_GET_REGION, &dvdRegion, sizeof(DVD_REGION),
		&dvdRegion, sizeof(DVD_REGION), &dwReturned, NULL);
	if (!bRet) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
	}
#else
	// The key follows a header of 4 bytes
	BYTE buf[4 + sizeof(DVD_RPC_KEY)] = {};
	BOOL bRet = ReportKey(NULL, pDevice, 0, DvdGetRpcKey, buf, sizeof(buf));
	CONST DVD_RPC_KEY* pRpcKey = (CONST DVD_RPC_KEY*)&buf[4];
	if (bRet && buf[1] < 2 + sizeof(DVD_RPC_KEY)) {
		OutputLog(standardError | fileDrive, "The drive returned no data for the region\n");
		bRet = FALSE;
	}
	else if (bRet && pRpcKey->RpcScheme != 1) {
		// The region is only valid if RpcScheme is 1
		OutputLog(standardError | fileDrive, "This drive doesn't enforce the region (RpcScheme: %u)\n", pRpcKey->RpcScheme);
		bRet = FALSE;
	}
	if (bRet) {
		// The drive returns 0 for its own region and 1 for the others. TypeCode is 0 if no region is set
		if (pRpcKey->TypeCode != 0) {
			dvdRegion.SystemRegion = (UCHAR)~pRpcKey->RegionMask;
		}
		dvdRegion.ResetCount = pRpcKey->UserResetsAvailable;
	}
#endif
	if (bRet) {
		OutputDVDGetRegion(&dvdRegion);
	}
	return bRet;
}

BOOL ScsiGetAddress(
	PDEVICE pDevice
) {
	DWORD dwReturned = 0;
	BOOL bRet = DeviceIoControl(pDevice->hDevice,
		IOCTL_SCSI_GET_ADDRESS, &pDevice->address, sizeof(SCSI_ADDRESS),
		&pDevice->address, sizeof(SCSI_ADDRESS), &dwReturned, NULL);
	if (bRet) {
		OutputScsiAddress(pDevice);
	}
	else {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
	}
	// Because USB drive failed
	return TRUE;
}

static UINT GetPlxtrReadCDDASize(
	BYTE bySubCode
) {
	switch (bySubCode) {
	case CDFLAG::_PLXTR_READ_CDDA::MainQ:
		return CD_RAW_SECTOR_SIZE + 16;
	case CDFLAG::_PLXTR_READ_CDDA::MainPack:
		return CD_RAW_SECTOR_WITH_SUBCODE_SIZE;
	case CDFLAG::_PLXTR_READ_CDDA::Raw:
		return CD_RAW_READ_SUBCODE_SIZE;
	case CDFLAG::_PLXTR_READ_CDDA::MainC2Raw:
		return CD_RAW_SECTOR_WITH_C2_294_AND_SUBCODE_SIZE;
	default:
		return CD_RAW_SECTOR_SIZE;
	}
}

BOOL ScsiPassThroughDirect(
	PEXT_ARG pExtArg,
	PDEVICE pDevice,
	LPVOID lpCdb,
	BYTE byCdbLength,
	LPVOID pvBuffer,
	INT nDataDirection,
	DWORD dwBufferLength,
	LPBYTE byScsiStatus,
	LPCTSTR pszFuncName,
	LONG lLineNum,
	BOOL bOutputMsg
) {
	SCSI_PASS_THROUGH_DIRECT_WITH_BUFFER swb = {};
#if defined(_WIN32)
	swb.Sptd.Length = sizeof(SCSI_PASS_THROUGH_DIRECT);
	swb.Sptd.PathId = pDevice->address.PathId;
	swb.Sptd.TargetId = pDevice->address.TargetId;
	swb.Sptd.Lun = pDevice->address.Lun;
	swb.Sptd.CdbLength = byCdbLength;
	swb.Sptd.SenseInfoLength = SENSE_BUFFER_SIZE;
	swb.Sptd.DataIn = (UCHAR)nDataDirection;
	swb.Sptd.DataTransferLength = dwBufferLength;
	swb.Sptd.TimeOutValue = pDevice->uiTimeOutValue;
	swb.Sptd.DataBuffer = pvBuffer;
	swb.Sptd.SenseInfoOffset =
		offsetof(SCSI_PASS_THROUGH_DIRECT_WITH_BUFFER, SenseData);
	memcpy(swb.Sptd.Cdb, lpCdb, byCdbLength);
#elif defined(__linux__)
	swb.io_hdr.interface_id = 'S';
	swb.io_hdr.dxfer_direction = nDataDirection;
	swb.io_hdr.cmd_len = byCdbLength;
	swb.io_hdr.mx_sb_len = sizeof(swb.Dummy);
	swb.io_hdr.dxfer_len = (unsigned int)dwBufferLength;
	swb.io_hdr.dxferp = pvBuffer;
	swb.io_hdr.cmdp = (unsigned char*)lpCdb;
	swb.io_hdr.sbp = swb.Dummy;
	swb.io_hdr.timeout = pDevice->uiTimeOutValue;
//	swb.io_hdr.flags = SG_FLAG_DIRECT_IO;
#elif defined(__APPLE__) && defined(__MACH__)
	// https://developer.apple.com/library/archive/documentation/DeviceDrivers/Conceptual/WorkingWithSAM/WWS_SAMDevInt/WWS_SAM_DevInt.html#//apple_ref/doc/uid/TP30000387-SW1
	IOReturn         err  = 0;
	IOVirtualRange* range = NULL;
	// Allocate a virtual range for the buffer. If we had more than 1 scatter-gather entry,
	// we would allocate more than 1 IOVirtualRange.
	if (NULL == (range = (IOVirtualRange*)malloc(sizeof(IOVirtualRange)))) {
		fprintf(stderr, "*********** ERROR Malloc'ing IOVirtualRange ***********\n\n");
		return FALSE;
	}
	// Set up the range. The address is just the buffer's address. The length is our request size.
	range->address = (IOVirtualAddress)pvBuffer;
	range->length  = dwBufferLength;

	// Set the actual CDB in the task
	SCSICommandDescriptorBlock cdb;
	memcpy(&cdb, lpCdb, byCdbLength);
	if (kIOReturnSuccess != (err = (*pDevice->hDevice)->SetCommandDescriptorBlock(pDevice->hDevice, cdb, byCdbLength))) {
		fprintf(stderr, "*********** ERROR Setting CDB ***********\n\n");
		return FALSE;
	}
	// Set the scatter-gather entry in the task
	if (kIOReturnSuccess != (err = (*pDevice->hDevice)->SetScatterGatherEntries(
		pDevice->hDevice, range, 1, dwBufferLength, nDataDirection))) {
		fprintf(stderr, "*********** ERROR Setting SG Entries ***********\n\n");
		return FALSE;
	}
	// Set the timeout in the task
	if (kIOReturnSuccess != (err = (*pDevice->hDevice)->SetTimeoutDuration(pDevice->hDevice, pDevice->uiTimeOutValue))) {
		fprintf(stderr, "*********** ERROR Setting Timeout ***********\n\n");
		return FALSE;
	}
#endif
	LPBYTE lpCmd = (LPBYTE)lpCdb;
	DWORD dwLength = sizeof(SCSI_PASS_THROUGH_DIRECT_WITH_BUFFER);
	DWORD dwReturned = 0;
	BOOL bRet = TRUE;
	BOOL bNoSense = FALSE;
	SetLastError(NO_ERROR);
	if (!DeviceIoControl(pDevice->hDevice
		, IOCTL_SCSI_PASS_THROUGH_DIRECT, &swb, dwLength, &swb, dwLength, &dwReturned, NULL)) {
		if (bOutputMsg) {
			OutputLastErrorNumAndString(pszFuncName, lLineNum);
		}
		bRet = FALSE;
		if (pExtArg) {
			if (!pExtArg->byScanProtectViaFile) {
				// When semaphore time out occurred, if doesn't execute sleep,
				// UNIT_ATTENSION errors occurs next ScsiPassThroughDirect executing.
				UINT milliseconds = 2500;
				OutputLog(standardError | fileMainError
					, "Please wait for %u milliseconds until the device is returned\n", milliseconds);
				Sleep(milliseconds);
				pDevice->FEATURE.bySetCDSpeed = FALSE;
			}
		}
	}
	else {
		if (swb.SenseData.SenseKey == SCSI_SENSE_NO_SENSE &&
			swb.SenseData.AdditionalSenseCode == SCSI_ADSENSE_NO_SENSE &&
			swb.SenseData.AdditionalSenseCodeQualifier == 0x00) {
			bNoSense = TRUE;
		}
#if defined(_WIN32)
		CONST BYTE byStatus = swb.Sptd.ScsiStatus;
#elif defined(__linux__)
		CONST BYTE byStatus = swb.io_hdr.status;
#elif defined(__APPLE__) && defined(__MACH__)
		CONST BYTE byStatus = (BYTE)swb.taskStatus;
#endif
		if (byStatus >= SCSISTAT_CHECK_CONDITION && !bNoSense) {
			if (bOutputMsg) {
				INT nLBA = 0;
				if (lpCmd[0] == 0x28 || lpCmd[0] == 0xa8 || lpCmd[0] == 0xad ||
					lpCmd[0] == 0xbe || lpCmd[0] == 0xd8) {
					nLBA = (lpCmd[2] << 24) + (lpCmd[3] << 16) + (lpCmd[4] << 8) + lpCmd[5];
				}
				OutputLog(standardError | fileMainError
					, "\r" STR_LBA "[F:%s][L:%ld]\n\tOpcode: %#02x\n"
					, nLBA, (UINT)nLBA, pszFuncName, lLineNum, lpCmd[0]);
				OutputScsiStatus(byStatus);
				OutputSenseData(&swb.SenseData);
			}
			if (swb.SenseData.SenseKey == SCSI_SENSE_UNIT_ATTENTION) {
				UINT milliseconds = 40000;
				OutputLog(standardError | fileMainError
					, "Please wait for %u milliseconds until the device is returned\n", milliseconds);
				Sleep(milliseconds);
			}
		}
	}
	if (bNoSense) {
		*byScsiStatus = SCSISTAT_GOOD;
	}
	else {
#if defined(_WIN32)
		*byScsiStatus = swb.Sptd.ScsiStatus;
#elif defined(__linux__)
		*byScsiStatus = swb.io_hdr.status;
#elif defined(__APPLE__) && defined(__MACH__)
		*byScsiStatus = swb.taskStatus;
		FreeAndNull(range);
#endif
	}
	if (bRet && *byScsiStatus == SCSISTAT_GOOD && lpCmd[0] == SCSIOP_PLXTR_READ_CDDA) {
		// Some adapters return good status with less data than requested
#if defined(_WIN32)
		CONST DWORD dwTransferred = swb.Sptd.DataTransferLength;
#elif defined(__linux__)
		CONST DWORD dwTransferred = dwBufferLength - (DWORD)swb.io_hdr.resid;
#elif defined(__APPLE__) && defined(__MACH__)
		CONST DWORD dwTransferred = (DWORD)swb.transferCount;
#endif
		UINT uiExpected = GetPlxtrReadCDDASize(lpCmd[10]) * lpCmd[9];
		if (uiExpected > (UINT)dwBufferLength) {
			uiExpected = (UINT)dwBufferLength;
		}
		if (dwTransferred < uiExpected) {
			CONST INT nLBA = (lpCmd[2] << 24) + (lpCmd[3] << 16) + (lpCmd[4] << 8) + lpCmd[5];
			// Some Prolific USB bridges (e.g. PL2773) take D8 as their own command when the LBA ends in 067B
			// and return good status without data. Read this sector together with the previous one to reach the drive
			if (lpCmd[4] == 0x06 && lpCmd[5] == 0x7b) {
				CONST UINT uiSectorSize = GetPlxtrReadCDDASize(lpCmd[10]);
				CONST UINT uiFirstLen = uiExpected < uiSectorSize ? uiExpected : uiSectorSize;
				CONST UINT uiRestLen = uiExpected - uiFirstLen;
				LPBYTE pBuf = NULL;
				LPBYTE lpBuf = NULL;
				if (!GetAlignedCallocatedBuffer(pDevice, &pBuf,
					uiSectorSize * 2 + uiRestLen, &lpBuf, _T(__FUNCTION__), __LINE__)) {
					return FALSE;
				}
				BYTE newCdb[CDB12GENERIC_LENGTH] = {};
				memcpy(newCdb, lpCmd, CDB12GENERIC_LENGTH);
				newCdb[5] = 0x7a;
				newCdb[9] = 2;
				bRet = ScsiPassThroughDirect(pExtArg, pDevice, newCdb, CDB12GENERIC_LENGTH, lpBuf,
					nDataDirection, (DWORD)uiSectorSize * 2, byScsiStatus, pszFuncName, lLineNum, bOutputMsg);
				if (bRet && *byScsiStatus == SCSISTAT_GOOD) {
					memcpy(pvBuffer, lpBuf + uiSectorSize, uiFirstLen);
					if (uiRestLen > 0) {
						newCdb[5] = 0x7c;
						newCdb[9] = (BYTE)(lpCmd[9] - 1);
						bRet = ScsiPassThroughDirect(pExtArg, pDevice, newCdb, CDB12GENERIC_LENGTH, lpBuf,
							nDataDirection, uiRestLen, byScsiStatus, pszFuncName, lLineNum, bOutputMsg);
						if (bRet && *byScsiStatus == SCSISTAT_GOOD) {
							memcpy((LPBYTE)pvBuffer + uiFirstLen, lpBuf, uiRestLen);
						}
					}
				}
				FreeAndNull(pBuf);
				if (bOutputMsg && bRet && *byScsiStatus == SCSISTAT_GOOD) {
					OutputLog(standardError | fileMainError
						, "\r" STR_LBA "D8 returned %u/%u bytes\n"
						"\tRead LBA %d and %d in one command instead, LBA %d dropped (known issue with Prolific USB bridges)\n"
						, nLBA, (UINT)nLBA, (UINT)dwTransferred, uiExpected, nLBA - 1, nLBA, nLBA - 1);
				}
				return bRet;
			}
			if (bOutputMsg) {
				OutputLog(standardError | fileMainError
					, "\r" STR_LBA "[F:%s][L:%ld]\n\tOpcode: %#02x\n\tShort transfer: %u/%u bytes\n"
					, nLBA, (UINT)nLBA, pszFuncName, lLineNum, lpCmd[0], (UINT)dwTransferred, uiExpected);
			}
			*byScsiStatus = SCSISTAT_CHECK_CONDITION;
		}
	}
	return bRet;
}

// https://support.microsoft.com/ja-jp/help/126369
// https://msdn.microsoft.com/en-us/library/windows/desktop/ff800832(v=vs.85).aspx
BOOL StorageQueryProperty(
	PDEVICE pDevice,
	LPBOOL lpBusTypeUSB
) {
	STORAGE_PROPERTY_QUERY query;
	query.QueryType = PropertyStandardQuery;
	query.PropertyId = StorageAdapterProperty;

	STORAGE_DESCRIPTOR_HEADER header = {};
	DWORD dwReturned = 0;
	if (!DeviceIoControl(pDevice->hDevice, IOCTL_STORAGE_QUERY_PROPERTY, &query
		, sizeof(STORAGE_PROPERTY_QUERY), &header, sizeof(STORAGE_DESCRIPTOR_HEADER), &dwReturned, FALSE)) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	PSTORAGE_ADAPTER_DESCRIPTOR adapterDescriptor =
		static_cast<PSTORAGE_ADAPTER_DESCRIPTOR>(calloc(header.Size, sizeof(BYTE)));
	if (!adapterDescriptor) {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
		return FALSE;
	}
	BOOL bRet = DeviceIoControl(pDevice->hDevice, IOCTL_STORAGE_QUERY_PROPERTY, &query
		, sizeof(STORAGE_PROPERTY_QUERY), adapterDescriptor, header.Size, &dwReturned, FALSE);
	if (bRet) {
		OutputStorageAdaptorDescriptor(adapterDescriptor, lpBusTypeUSB);
#if 0
		if (adapterDescriptor->MaximumTransferLength > 65536) {
			pDevice->uiMaxTransferLength = 65536;
			OutputDriveLog("uiMaxTransferLength changed [%lu] -> [%lu]\n"
				, adapterDescriptor->MaximumTransferLength, pDevice->uiMaxTransferLength);
		}
		else {
#endif
			pDevice->uiMaxTransferLength = adapterDescriptor->MaximumTransferLength;
#if 0
		}
#endif
		pDevice->AlignmentMask = (UINT_PTR)(adapterDescriptor->AlignmentMask);
#if defined(_WIN32)
		// A transfer of MaximumTransferLength bytes from a buffer that is not page-aligned
		// spans one page more than MaximumTransferLength / page size. Some miniports refuse it
		// (atapi.sys on Windows XP: MaximumTransferLength 0x20000, 33 pages -> ERROR_INVALID_PARAMETER),
		// so align every transfer buffer at least to the page size.
		SYSTEM_INFO si = {};
		GetSystemInfo(&si);
		if (si.dwPageSize > 0 && pDevice->AlignmentMask < (UINT_PTR)si.dwPageSize - 1) {
			pDevice->AlignmentMask = (UINT_PTR)si.dwPageSize - 1;
		}
#endif
	}
	else {
		OutputLastErrorNumAndString(_T(__FUNCTION__), __LINE__);
	}
	FreeAndNull(adapterDescriptor);
	return bRet;
}

