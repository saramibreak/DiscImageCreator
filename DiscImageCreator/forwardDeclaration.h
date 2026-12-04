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

#define BD_DRIVE_MAX_SPEED	(12)
#define DVD_DRIVE_MAX_SPEED	(16)
#define DRIVE_VENDOR_ID_SIZE (8)
#define DRIVE_PRODUCT_ID_SIZE (16)
#define DRIVE_VERSION_ID_SIZE (4)

#define DISC_MAIN_DATA_SIZE		(2048)
#define CD_RAW_READ_C2_294_SIZE	(294)
#define CD_RAW_SECTOR_SIZE		(2352)
#define CD_RAW_SECTOR_WITH_C2_294_SIZE				(2352 + 294)
#define CD_RAW_SECTOR_WITH_C2_294_AND_SUBCODE_SIZE	(2352 + 294 + 96)
#define DVD_RAW_SECTOR_SIZE_2064	(2064)
#define DVD_RAW_SECTOR_SIZE_2236	(2236)
#define DVD_RAW_SECTOR_SIZE_2304	(2304)
#define DVD_RAW_SECTOR_SIZE_2384	(2384)
#define DVD_RAW_SECTOR_SIZE_2816	(2816)
#define F1_BUFFER_SIZE			(2816) // 0xb00
#define F1_READ_SECTOR_SIZE		(10)
#define BYTE_SIZE_PER_SAMPLE	(4)

#define MAXIMUM_NUMBER_INDEXES		(100)
#define SESSION_TO_SESSION_SKIP_LBA (11400)
#define LEADOUT_SIZE_OF_MULTISESSION (6750)
#define FIRST_PREGAP_LBA_FOR_GD		(44850)
#define FIRST_LBA_FOR_GD			(45000)
#define MAX_LBA_OF_CD				(449850) // MSF 100:00:00
#define LEADIN_START_LBA_SESSION_1	(-10000)
#define LEADIN_START_LBA_SESSION_2	(-20149)
#define FIRST_TRACK_PREGAP_SIZE		(150)
#define LAST_TRACK_LEADOUT_SIZE		(100)	// Max for Plextor

#define FIRST_ERROR_OF_LEADOUT		(296000) // Ring data of Sega Saturn
#define SECOND_ERROR_OF_LEADOUT		(328000) // Ring data of Sega Saturn

#define SYNC_SIZE				(12)
#define HEADER_SIZE				(4)
#define MAINHEADER_MODE1_SIZE	(SYNC_SIZE + HEADER_SIZE)
#define SUBHEADER_SIZE			(8)

#define ADR_ENCODES_6	(0x06)

#define PATH_TABLE_RECORD_SIZE	(65535)
#define THREEDO_DIR_HEADER_SIZE	(20)
#define THREEDO_DIR_ENTRY_SIZE	(72)

#define META_CATALOG_SIZE		(13 + 1)
#define META_ISRC_SIZE			(12 + 1)
#define META_ADR6_SIZE			(16 + 1)
#define META_CDTEXT_SIZE		(160 + 1)
#define MAX_CDTEXT_LANG         (8)

#define EXELBA_STORE_SIZE (6144) // TODO
#define EXENAME_STORE_SIZE (64) // TODO
// https://en.wikipedia.org/wiki/ISO_9660
// ISO 9660 Level 1: File names are limited to eight characters with a three-character extension. Directory names are limited to eight characters.
// Rock Ridge: Longer file names (up to 255 bytes)
// Joliet: filenames to be up to 64 Unicode characters in length.
// Romeo: long filenames up to 128 characters
#define MAX_FNAME_FOR_VOLUME (255 + 1)
#define MIN_LEN_DR (34)

#define FILE_VERSION_SIZE (256)
#define MAX_PARAMSFO_NUM (8)

#define MAX_READ_ERROR_FILE_COUNT (16)

#if defined (_WIN32) && defined (UNICODE)
#define CHARWIDTH "h"
#define WCHARWIDTH "l"
#else
#define CHARWIDTH
#define WCHARWIDTH
#endif

#if defined(_WIN32)
#define SCSI_XFER_NONE    SCSI_IOCTL_DATA_UNSPECIFIED
#define SCSI_XFER_OUT     SCSI_IOCTL_DATA_OUT
#define SCSI_XFER_IN      SCSI_IOCTL_DATA_IN
#define SCSI_XFER_UNSPEC  SCSI_IOCTL_DATA_UNSPECIFIED
#elif defined(__linux__)
#define SCSI_XFER_NONE    SG_DXFER_NONE
#define SCSI_XFER_OUT     SG_DXFER_TO_DEV
#define SCSI_XFER_IN      SG_DXFER_FROM_DEV
#define SCSI_XFER_UNSPEC  SG_DXFER_NONE
#elif defined(__APPLE__) && defined(__MACH__)
typedef enum {
    SCSI_XFER_NONE   = kSCSIDataTransfer_NoDataTransfer,
    SCSI_XFER_OUT    = kSCSIDataTransfer_FromInitiatorToTarget,
    SCSI_XFER_IN     = kSCSIDataTransfer_FromTargetToInitiator,
    SCSI_XFER_UNSPEC = kSCSIDataTransfer_NoDataTransfer
} odd_scsi_xfer_t;
#endif

// PLEXTOR specified command
#if 0
#define SCSIOP_PLXTR_GET_AUTH		(0xD4)
#define SCSIOP_PLXTR_SEND_AUTH		(0xD5)
#endif
#define SCSIOP_PLXTR_READ_CDDA		(0xD8)
#if 0
#define SCSIOP_PLXTR_READ_CDDA_MSF	(0xD9)
#define SCSIOP_PLXTR_PLEXERASER		(0xE3)
#define SCSIOP_PLXTR_AS_RD			(0xE4)
#define SCSIOP_PLXTR_AS_WR			(0xE5)
#define SCSIOP_SBC_FLUSH_CACHE		(0xE7)
#endif
#define SCSIOP_PLXTR_EXTEND			(0xE9)
#if 0
#define SCSIOP_PLXTR_QCHECK			(0xEA)
#define SCSIOP_PLXTR_PREC_SPD		(0xEB)
#define SCSIOP_PLXTR_EXTEND2		(0xED)
#endif
#define SCSIOP_PLXTR_RESET			(0xEE)
#define SCSIOP_PLXTR_READ_EEPROM	(0xF1)
#if 0
#define SCSIOP_PLXTR_SCAN_TA_FETE	(0xF3)
#define SCSIOP_PLXTR_FETE_READOUT	(0xF5)
#endif

#if 0
#define PLXTR_FLAG_GET_MODE		(0x00)
#define PLXTR_FLAG_SET_MODE		(0x10)
#endif
#define PLXTR_FLAG_SPEED_READ	(0xBB)

// SONY,APPLE specified command
// ftp://ftp.t10.org/t10/document.95/95-104r0.pdf
#define SCSIOP_SONY_READ_CDDA			(0xD8)
#if 0
#define SCSIOP_SONY_READ_CDDA_MSF		(0xD9)
#define SCSIOP_SONY_READ_ALL_SUBCODES	(0xDF)
#define SCSIOP_SONY_WRITE_START			(0x50)
#define SCSIOP_SONY_WRITE_CONTINUE		(0x51)
#define SCSIOP_SONY_DISCONTINUE			(0x52)
#define SCSIOP_SONY_READ_MASTER_CUE		(0x59)
#define SCSIOP_SONY_CLOSE_TRACK			(0x5A)
#define SCSIOP_SONY_FINALIZE			(0x5B)
#define SCSIOP_SONY_FLUSH				(0x5D)
#define SCSIOP_SONY_RESERVE_TRACK		(0x53)
#define SCSIOP_SONY_WRITE_TRACK			(0x5E)
#define SCSIOP_SONY_RECOVER_TRACK		(0x5F)
#endif

// PIONEER specified command
// http://www.pioneerelectronics.com/pio/pe/images/portal/cit_3424/31636562SCSI-2RefManV31.pdf
#if 0
#define SCSIOP_PIONEER_SCAN_CD				(0xCD)
#endif
#define SCSIOP_PIONEER_READ_CDDA			(0xD8)
#if 0
#define SCSIOP_PIONEER_READ_CDDA_MSF		(0xD9)
#define SCSIOP_PIONEER_SET_CD_SPEED			(0xDA)
#define SCSIOP_PIONEER_READ_CDXA			(0xDB)
#define SCSIOP_PIONEER_READ_ALL_SUBCODE		(0xDF)
#define SCSIOP_PIONEER_READ_DRIVE_STATUS	(0xE0)
#define SCSIOP_PIONEER_WRITE_CDP			(0xE3)
#define SCSIOP_PIONEER_READ_CDP				(0xE4)
#endif

#define DESCRAMBLE_INVALID_SYNC		(1)
#define DESCRAMBLE_INVALID_EDC		(2)
#define DESCRAMBLE_INVALID_ECC		(4)

#define RETURNED_EXIST_C2_ERROR				(FALSE)
#define RETURNED_NO_C2_ERROR_1ST			(TRUE)
#define RETURNED_NO_C2_ERROR_BUT_BYTE_ERROR	(2)
#define RETURNED_CONTINUE					(3)
#define RETURNED_SKIP_LBA					(4)
#define RETURNED_FALSE						(5)

#define MAKEUINT(a, b)      (((WORD)(((UINT_PTR)(a)) & 0xffff)) | ((UINT)((WORD)(((UINT_PTR)(b)) & 0xffff))) << 16)
#define MAKEDWORD(a, b)      (((WORD)(((DWORD_PTR)(a)) & 0xffff)) | ((DWORD)((WORD)(((DWORD_PTR)(b)) & 0xffff))) << 16)
#define MAKEUINT64(a, b)      (((UINT)(((UINT_PTR)(a)) & 0xffffffff)) | ((UINT64)((UINT)(((UINT_PTR)(b)) & 0xffffffff))) << 32)
#define MAKEDWORD64(a, b)      (((DWORD)(((DWORD_PTR)(a)) & 0xffffffff)) | ((DWORD64)((DWORD)(((DWORD_PTR)(b)) & 0xffffffff))) << 32)

#define SIZE_OF_ARRAY(array)    (sizeof(array)/sizeof(array[0]))

struct _LOG_FILE;
typedef struct _LOG_FILE LOG_FILE;
struct _EXT_ARG;
typedef struct _EXT_ARG *PEXT_ARG;
struct _DEVICE;
typedef struct _DEVICE *PDEVICE;
struct _DISC;
typedef struct _DISC *PDISC;
struct _DISC_PER_SECTOR;
typedef struct _DISC_PER_SECTOR *PDISC_PER_SECTOR;
struct _MAIN_HEADER;
typedef struct _MAIN_HEADER *PMAIN_HEADER;
struct _SUBCH;
typedef struct _SUBCH *PSUBCH;
struct _HASH_CHUNK;
typedef struct _HASH_CHUNK HASH_CHUNK, *PHASH_CHUNK;
struct _MESSAGE_DIGEST_CHUNK;
typedef struct _MESSAGE_DIGEST_CHUNK *PMESSAGE_DIGEST_CHUNK;
