#pragma once

// Remaining legacy DVD/BD definitions. Source/license review still required.
// Physical format length verified against MMC-6 rev 2g Table 32.
// Internal compatibility header; use defineForLinux.h as the public entry point.

// format 0x00 - DvdPhysicalDescriptor

typedef struct _DVD_FULL_LAYER_DESCRIPTOR {
	DVD_LAYER_DESCRIPTOR commonHeader;
	UCHAR MediaSpecific[2031];
} DVD_FULL_LAYER_DESCRIPTOR, *PDVD_FULL_LAYER_DESCRIPTOR;

static_assert(sizeof(DVD_FULL_LAYER_DESCRIPTOR) == 2048, "DVD physical format payload size");
static_assert(offsetof(DVD_FULL_LAYER_DESCRIPTOR, MediaSpecific) == 17, "DVD media-specific data offset");

// format 0x05 - not defined in enum
typedef struct _DVD_COPYRIGHT_MANAGEMENT_DESCRIPTOR {
	union {
		struct {
			UCHAR CopyProtectionMode : 4;
			UCHAR ContentGenerationManagementSystem : 2;
			UCHAR CopyProtectedSector : 1;
			UCHAR CopyProtectedMaterial : 1;
		} Dvdrom;
		struct {
			UCHAR Reserved0001 : 4;
			UCHAR ContentGenerationManagementSystem : 2;
			UCHAR Reserved0002 : 1;
			UCHAR CopyProtectedMaterial : 1;
		} DvdRecordable_Version1;
		struct {
			UCHAR Reserved0003;
		} Dvdram;
		struct {
			UCHAR Reserved0004 : 2;
			UCHAR ADP_TY : 2; // what is this mean?
			UCHAR Reserved0005 : 4;
		} DvdRecordable;
		UCHAR CPR_MAI;
	};
	UCHAR Reserved0[3];
} DVD_COPYRIGHT_MANAGEMENT_DESCRIPTOR, *PDVD_COPYRIGHT_MANAGEMENT_DESCRIPTOR;

// format 0x06 (media ID) is unstructured in public spec
// format 0x07 (media key block) is unstructured in public spec
// format 0x08 (DVD-RAM DDS) is unstructured in public spec

// format 0x09 - not defined in enum
// This is valid for DVD-RAM and also HD DVD-RAM
typedef struct _DVD_RAM_MEDIUM_STATUS {
	UCHAR Reserved0 : 1;
	UCHAR PersistentWriteProtect : 1;
	UCHAR CartridgeWriteProtect : 1;
	UCHAR MediaSpecificWriteInhibit : 1;
	UCHAR Reserved1 : 2;
	UCHAR CartridgeNotSealed : 1;
	UCHAR MediaInCartridge : 1;
	UCHAR DiscTypeIdentification;
	UCHAR Reserved2;
	UCHAR MediaSpecificWriteInhibitInformation;
} DVD_RAM_MEDIUM_STATUS, *PDVD_RAM_MEDIUM_STATUS;

// format 0x0A - not defined in enum
typedef struct _DVD_RAM_SPARE_AREA_INFORMATION {
	UCHAR FreePrimarySpareSectors[4];
	UCHAR FreeSupplementalSpareSectors[4];
	UCHAR AllocatedSupplementalSpareSectors[4];
} DVD_RAM_SPARE_AREA_INFORMATION, *PDVD_RAM_SPARE_AREA_INFORMATION;

// format 0x0B - not defined in enum
typedef struct _DVD_RAM_RECORDING_TYPE {
	UCHAR Reserved0 : 4;
	UCHAR RealTimeData : 1;
	UCHAR Reserved1 : 3;
	UCHAR Reserved2[3];
} DVD_RAM_RECORDING_TYPE, *PDVD_RAM_RECORDING_TYPE;

// format 0x0C (RMD in last border-out) is unstructured in public spec
// format 0x0D - not defined in enum
typedef struct _DVD_RECORDING_MANAGEMENT_AREA_DATA {
	UCHAR LastRecordedRMASectorNumber[4];
#if !defined(__midl)
	UCHAR RMDBytes[0];
#endif
} DVD_RECORDING_MANAGEMENT_AREA_DATA, *PDVD_RECORDING_MANAGEMENT_AREA_DATA;

// format 0x0E - not define in enum
typedef struct _DVD_PRERECORDED_INFORMATION {
	UCHAR FieldID_1;
	UCHAR DiscApplicationCode;
	UCHAR DiscPhysicalCode;
	UCHAR LastAddressOfDataRecordableArea[3];
	UCHAR ExtensionCode : 4; // -R for general/authoring v2.0
	UCHAR PartVers1on : 4; // -R for general/authoring v2.0
	UCHAR Reserved0;
	UCHAR FieldID_2;
	UCHAR OpcSuggestedCode;
	UCHAR WavelengthCode;
	UCHAR WriteStrategyCode[4];
	UCHAR Reserved2;
	UCHAR FieldID_3;
	UCHAR ManufacturerId_3[6];
	UCHAR Reserved3;
	UCHAR FieldID_4;
	UCHAR ManufacturerId_4[6];
	UCHAR Reserved4;
	UCHAR FieldID_5;
	UCHAR ManufacturerId_5[6];
	UCHAR Reserved5;
	UCHAR Reserved99[24];
} DVD_PRERECORDED_INFORMATION, *PDVD_PRERECORDED_INFORMATION;

// format 0x0F - not defined in enum
typedef struct _DVD_UNIQUE_DISC_IDENTIFIER {
	UCHAR Reserved0[2];
	UCHAR RandomNumber[2];
	UCHAR Year[4];   // ASCII?
	UCHAR Month[2];  // ASCII?
	UCHAR Day[2];    // ASCII?
	UCHAR Hour[2];   // ASCII?
	UCHAR Minute[2]; // ASCII?
	UCHAR Second[2]; // ASCII?
} DVD_UNIQUE_DISC_IDENTIFIER, *PDVD_UNIQUE_DISC_IDENTIFIER;

// format 0x10 - not define in enum - use DVD_LAYER_DESCRIPTOR structure above
// format 0x11 (ADIP information) is unstructured in public spec
// formats 0x12, 0x15 are is unstructured in public spec
// formats 0x13, 0x14, 0x16 through 0x18 are not yet defined

// format 0x19 - not defined in enum
typedef struct _HD_DVD_R_MEDIUM_STATUS {
	UCHAR ExtendedTestZone : 1;
	UCHAR Reserved1 : 7;
	UCHAR NumberOfRemainingRMDsInRDZ;
	UCHAR NumberOfRemainingRMDsInCurrentRMZ[2];
} HD_DVD_R_MEDIUM_STATUS, *PHD_DVD_R_MEDIUM_STATUS;

// format 0x1A (HD DVD-R - Last recorded RMD in the latest R) is unstructured in public spec
// formats 0x1B through 0x1F are not yet defined

// format 0x20 - not define in enum
typedef struct _DVD_DUAL_LAYER_RECORDING_INFORMATION {
	UCHAR Reserved0 : 7;
	UCHAR Layer0SectorsImmutable : 1;
	UCHAR Reserved1[3];
	UCHAR Layer0Sectors[4];
} DVD_DUAL_LAYER_RECORDING_INFORMATION, *PDVD_DUAL_LAYER_RECORDING_INFORMATION;

// format 0x21 - not define in enum
typedef struct _DVD_DUAL_LAYER_MIDDLE_ZONE_START_ADDRESS {
	UCHAR Reserved0 : 7;
	UCHAR InitStatus : 1;
	UCHAR Reserved1[3];
	UCHAR ShiftedMiddleAreaStartAddress[4];
} DVD_DUAL_LAYER_MIDDLE_ZONE_START_ADDRESS, *PDVD_DUAL_LAYER_MIDDLE_ZONE_START_ADDRESS;

// format 0x22 - not define in enum
typedef struct _DVD_DUAL_LAYER_JUMP_INTERVAL_SIZE {
	UCHAR Reserved1[4];
	UCHAR JumpIntervalSize[4];
} DVD_DUAL_LAYER_JUMP_INTERVAL_SIZE, *PDVD_DUAL_LAYER_JUMP_INTERVAL_SIZE;

// format 0x23 - not define in enum
typedef struct _DVD_DUAL_LAYER_MANUAL_LAYER_JUMP {
	UCHAR Reserved1[4];
	UCHAR ManualJumpLayerAddress[4];
} DVD_DUAL_LAYER_MANUAL_LAYER_JUMP, *PDVD_DUAL_LAYER_MANUAL_LAYER_JUMP;

// format 0x24 - not define in enum
typedef struct _DVD_DUAL_LAYER_REMAPPING_INFORMATION {
	UCHAR Reserved1[4];
	UCHAR RemappingAddress[4];
} DVD_DUAL_LAYER_REMAPPING_INFORMATION, *PDVD_DUAL_LAYER_REMAPPING_INFORMATION;

// formats 0x25 through 0x2F are not yet defined

// format 0x30 - not defined in enum (common header)
typedef struct _DVD_DISC_CONTROL_BLOCK_HEADER {
	UCHAR ContentDescriptor[4];
	union {
		struct {
			UCHAR ReservedDoNotUse_UseAsByteInstead_0[3];
			UCHAR RecordingWithinTheUserDataArea : 1;
			UCHAR ReadingDiscControlBlocks : 1;
			UCHAR FormattingTheMedium : 1;
			UCHAR ModificationOfThisDiscControlBlock : 1;
			UCHAR ReservedDoNotUse_UseAsByteInstead_1 : 4;
		};
		UCHAR AsByte[4];
	} ProhibitedActions;
	UCHAR VendorId[32]; // actually "non-specified" data
						// UCHAR DCBData[32728];
} DVD_DISC_CONTROL_BLOCK_HEADER, *PDVD_DISC_CONTROL_BLOCK_HEADER;

// publicly defined DCB types
typedef enum _DISC_CONTROL_BLOCK_TYPE {
	FormattingDiscControlBlock = 0x46444300, // 'FDC\0'
	WriteInhibitDiscControlBlock = 0x57444300, // 'WDC\0'
	SessionInfoDiscControlBlock = 0x53444300, // 'SDC\0'
	DiscControlBlockList = 0xFFFFFFFF
} DISC_CONTROL_BLOCK_TYPE, *PDISC_CONTROL_BLOCK_TYPE;

// format 0x30 - not defined in enum -- Format DCB, not in MMC.

// format 0x30 - not defined in enum -- Write Inhibit DCB
typedef struct _DVD_DISC_CONTROL_BLOCK_WRITE_INHIBIT {
	DVD_DISC_CONTROL_BLOCK_HEADER header;
	UCHAR UpdateCount[4];
	union {
		struct {
			UCHAR ReservedDoNotUse_UseAsByteInstead_0[3];
			UCHAR WriteProtectStatus : 2;
			UCHAR ReservedDoNotUse_UseAsByteInstead_1 : 5;
			UCHAR UpdateRequiresPassword : 1;
		};
		UCHAR AsByte[4];
	} WriteProtectActions;
	UCHAR Reserved0[16];
	UCHAR UpdatePassword[32];
	UCHAR Reserved1[32672];
} DVD_DISC_CONTROL_BLOCK_WRITE_INHIBIT, *PDVD_DISC_CONTROL_BLOCK_WRITE_INHIBIT;

// format 0x30 - not defined in enum - Session DCB
typedef struct _DVD_DISC_CONTROL_BLOCK_SESSION_ITEM {
	UCHAR AsByte[16]; // not publicly defined?
} DVD_DISC_CONTROL_BLOCK_SESSION_ITEM, *PDVD_DISC_CONTROL_BLOCK_SESSION_ITEM;
typedef struct _DVD_DISC_CONTROL_BLOCK_SESSION {
	DVD_DISC_CONTROL_BLOCK_HEADER header;
	UCHAR SessionNumber[2];
	UCHAR Reserved0[22];
	UCHAR DiscID[32];
	UCHAR Reserved1[32];
	DVD_DISC_CONTROL_BLOCK_SESSION_ITEM SessionItem[504];
	UCHAR Reserved2[24576]; // 3 Repetitions of bytes 0 through 8191
} DVD_DISC_CONTROL_BLOCK_SESSION, *PDVD_DISC_CONTROL_BLOCK_SESSION;

// format 0x30 - not defined in enum - DCB list
typedef struct _DVD_DISC_CONTROL_BLOCK_LIST_DCB {
	UCHAR DcbIdentifier[4];
} DVD_DISC_CONTROL_BLOCK_LIST_DCB, *PDVD_DISC_CONTROL_BLOCK_LIST_DCB;
typedef struct _DVD_DISC_CONTROL_BLOCK_LIST {
	DVD_DISC_CONTROL_BLOCK_HEADER header;
	UCHAR Reserved0;
	UCHAR ReadabldDCBs;
	UCHAR Reserved1;
	UCHAR WritableDCBs;
#if !defined(__midl)
	DVD_DISC_CONTROL_BLOCK_LIST_DCB Dcbs[0];
#endif
} DVD_DISC_CONTROL_BLOCK_LIST, *PDVD_DISC_CONTROL_BLOCK_LIST;

// format 0x31 (MTA ECC Block) is unstructured in public spec
// formats 0x32 through 0xBF are not yet defined

// format 0xC0 - not defined in enum
typedef struct _DVD_WRITE_PROTECTION_STATUS {
	UCHAR SoftwareWriteProtectUntilPowerdown : 1;
	UCHAR MediaPersistentWriteProtect : 1;
	UCHAR CartridgeWriteProtect : 1;
	UCHAR MediaSpecificWriteProtect : 1;
	UCHAR Reserved0 : 4;
	UCHAR Reserved1[3];
} DVD_WRITE_PROTECTION_STATUS, *PDVD_WRITE_PROTECTION_STATUS;

// formats 0xC1 through 0x7F are not yet defined
// format 0x80 (AACS volume identifier) is unstructured in public spec
// format 0x81 (Pre-Recorded AACS media serial number) is unstructured in public spec
// format 0x82 (AACS media identifier) is unstructured in public spec
// format 0x83 (AACS media key block) is unstructured in public spec
// formats 0x84 through 0x8F are not yet defined

// format 0x90 - not defined in enum
typedef struct _DVD_LIST_OF_RECOGNIZED_FORMAT_LAYERS_TYPE_CODE {
	UCHAR TypeCodeOfFormatLayer[2];
} DVD_LIST_OF_RECOGNIZED_FORMAT_LAYERS, *PDVD_LIST_OF_RECOGNIZED_FORMAT_LAYERS;
typedef struct _DVD_LIST_OF_RECOGNIZED_FORMAT_LAYERS {
	UCHAR NumberOfRecognizedFormatLayers;
	UCHAR OnlineFormatlayer : 2;
	UCHAR Reserved1 : 2;
	UCHAR DefaultFormatLayer : 2;
	UCHAR Reserved2 : 2;
	// DVD_LIST_OF_RECOGNIZED_FORMAT_LAYERS_TYPE_CODE TypeCodes[0];
} DVD_LIST_OF_RECOGNIZED_FORMAT_LAYERS_TYPE_CODE, *PDVD_LIST_OF_RECOGNIZED_FORMAT_LAYERS_TYPE_CODE;

// formats 0x91 through 0xFE are not yet defined

// format 0xFF - not defined in enum
typedef struct _DVD_STRUCTURE_LIST_ENTRY {
	UCHAR FormatCode;
	UCHAR Reserved0 : 6;
	UCHAR Readable : 1;
	UCHAR Sendable : 1;
	UCHAR FormatLength[2];
} DVD_STRUCTURE_LIST_ENTRY, *PDVD_STRUCTURE_LIST_ENTRY;

// BD Disc Structures

// format 0x00 (BD Disc Information) is unstructured in public spec
// format 0x08 (BD Disc Definition Structure) is unstructured in public spec
// format 0x09 (BD Cartridge Status) is identical to DVD_RAM_MEDIUM_STATUS but
// only CartridgeWriteProtect, CartridgeNotSealed and MediaInCartridge are
// valid. Other fields are reserved.

// format 0x09 (BD Spare Area Information) - not defined in enum
typedef struct _DVD_BD_SPARE_AREA_INFORMATION {
	UCHAR Reserved1[4];
	UCHAR NumberOfFreeSpareBlocks[4];
	UCHAR NumberOfAllocatedSpareBlocks[4];
} DVD_BD_SPARE_AREA_INFORMATION, *PDVD_BD_SPARE_AREA_INFORMATION;

// format 0x12 (BD Raw Defect List). DFL is not fully defined in public spec

// format 0x30 (BD Physical Access Control).
typedef struct _BD_PAC_HEADER {
	UCHAR PACId[3];
	UCHAR PACFormatNumber;
	UCHAR PACUpdateCount[4];
	UCHAR UnknownPACRules[4];
	UCHAR UnkownPACEntireDiscFlag;
	UCHAR Reserved1[2];
	UCHAR NumberOfSegments;
	UCHAR Segments[8][32];
	UCHAR Reserved2[112];
} BD_PAC_HEADER, *PBD_PAC_HEADER;

// Primary PAC is unstructured in public spec

// Disc Write Protect PAC
typedef struct _BD_DISC_WRITE_PROTECT_PAC {
	BD_PAC_HEADER Header;
	UCHAR KnownPACEntireDiscFlags;
	UCHAR Reserved1[3];
	UCHAR WriteProtectControlByte;
	UCHAR Reserved2[7];
	UCHAR WriteProtectPassword[32];
} BD_DISC_WRITE_PROTECT_PAC, *PBD_DISC_WRITE_PROTECT_PAC;
