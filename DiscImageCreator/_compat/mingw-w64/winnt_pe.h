/**
 * This file is part of the mingw-w64 runtime package.
 * No warranty is given; refer to the file DISCLAIMER within this package.
 */
// Modified for DiscImageCreator on 2026-11-27 (JST).
// Source: winnt.h; see README.md and DISCLAIMER files.
// Selected PE declarations/macros; DWORD/LONG -> UINT/INT; preserve BYTE import name, legacy alignment and ordinal expression types. No upstream pack changes.
#pragma once

#define IMAGE_DOS_SIGNATURE 0x5A4D

#define IMAGE_OS2_SIGNATURE 0x454E

#define IMAGE_OS2_SIGNATURE_LE 0x454C

#define IMAGE_VXD_SIGNATURE 0x454C

#define IMAGE_NT_SIGNATURE 0x00004550

typedef struct _IMAGE_DOS_HEADER {
      WORD e_magic;
      WORD e_cblp;
      WORD e_cp;
      WORD e_crlc;
      WORD e_cparhdr;
      WORD e_minalloc;
      WORD e_maxalloc;
      WORD e_ss;
      WORD e_sp;
      WORD e_csum;
      WORD e_ip;
      WORD e_cs;
      WORD e_lfarlc;
      WORD e_ovno;
      WORD e_res[4];
      WORD e_oemid;
      WORD e_oeminfo;
      WORD e_res2[10];
      INT e_lfanew;
    } IMAGE_DOS_HEADER,*PIMAGE_DOS_HEADER;

typedef struct _IMAGE_OS2_HEADER {
      WORD ne_magic;
      CHAR ne_ver;
      CHAR ne_rev;
      WORD ne_enttab;
      WORD ne_cbenttab;
      INT ne_crc;
      WORD ne_flags;
      WORD ne_autodata;
      WORD ne_heap;
      WORD ne_stack;
      INT ne_csip;
      INT ne_sssp;
      WORD ne_cseg;
      WORD ne_cmod;
      WORD ne_cbnrestab;
      WORD ne_segtab;
      WORD ne_rsrctab;
      WORD ne_restab;
      WORD ne_modtab;
      WORD ne_imptab;
      INT ne_nrestab;
      WORD ne_cmovent;
      WORD ne_align;
      WORD ne_cres;
      BYTE ne_exetyp;
      BYTE ne_flagsothers;
      WORD ne_pretthunks;
      WORD ne_psegrefbytes;
      WORD ne_swaparea;
      WORD ne_expver;
    } IMAGE_OS2_HEADER,*PIMAGE_OS2_HEADER;

typedef struct _IMAGE_VXD_HEADER {
      WORD e32_magic;
      BYTE e32_border;
      BYTE e32_worder;
      UINT e32_level;
      WORD e32_cpu;
      WORD e32_os;
      UINT e32_ver;
      UINT e32_mflags;
      UINT e32_mpages;
      UINT e32_startobj;
      UINT e32_eip;
      UINT e32_stackobj;
      UINT e32_esp;
      UINT e32_pagesize;
      UINT e32_lastpagesize;
      UINT e32_fixupsize;
      UINT e32_fixupsum;
      UINT e32_ldrsize;
      UINT e32_ldrsum;
      UINT e32_objtab;
      UINT e32_objcnt;
      UINT e32_objmap;
      UINT e32_itermap;
      UINT e32_rsrctab;
      UINT e32_rsrccnt;
      UINT e32_restab;
      UINT e32_enttab;
      UINT e32_dirtab;
      UINT e32_dircnt;
      UINT e32_fpagetab;
      UINT e32_frectab;
      UINT e32_impmod;
      UINT e32_impmodcnt;
      UINT e32_impproc;
      UINT e32_pagesum;
      UINT e32_datapage;
      UINT e32_preload;
      UINT e32_nrestab;
      UINT e32_cbnrestab;
      UINT e32_nressum;
      UINT e32_autodata;
      UINT e32_debuginfo;
      UINT e32_debuglen;
      UINT e32_instpreload;
      UINT e32_instdemand;
      UINT e32_heapsize;
      BYTE e32_res3[12];
      UINT e32_winresoff;
      UINT e32_winreslen;
      WORD e32_devid;
      WORD e32_ddkver;
    } IMAGE_VXD_HEADER,*PIMAGE_VXD_HEADER;

typedef struct _IMAGE_FILE_HEADER {
      WORD Machine;
      WORD NumberOfSections;
      UINT TimeDateStamp;
      UINT PointerToSymbolTable;
      UINT NumberOfSymbols;
      WORD SizeOfOptionalHeader;
      WORD Characteristics;
    } IMAGE_FILE_HEADER,*PIMAGE_FILE_HEADER;

#define IMAGE_SIZEOF_FILE_HEADER 20

#define IMAGE_FILE_RELOCS_STRIPPED 0x0001

#define IMAGE_FILE_EXECUTABLE_IMAGE 0x0002

#define IMAGE_FILE_LINE_NUMS_STRIPPED 0x0004

#define IMAGE_FILE_LOCAL_SYMS_STRIPPED 0x0008

#define IMAGE_FILE_AGGRESIVE_WS_TRIM 0x0010

#define IMAGE_FILE_LARGE_ADDRESS_AWARE 0x0020

#define IMAGE_FILE_BYTES_REVERSED_LO 0x0080

#define IMAGE_FILE_32BIT_MACHINE 0x0100

#define IMAGE_FILE_DEBUG_STRIPPED 0x0200

#define IMAGE_FILE_REMOVABLE_RUN_FROM_SWAP 0x0400

#define IMAGE_FILE_NET_RUN_FROM_SWAP 0x0800

#define IMAGE_FILE_SYSTEM 0x1000

#define IMAGE_FILE_DLL 0x2000

#define IMAGE_FILE_UP_SYSTEM_ONLY 0x4000

#define IMAGE_FILE_BYTES_REVERSED_HI 0x8000

#define IMAGE_FILE_MACHINE_UNKNOWN 0

#define IMAGE_FILE_MACHINE_I386 0x014c

#define IMAGE_FILE_MACHINE_R3000 0x0162

#define IMAGE_FILE_MACHINE_R4000 0x0166

#define IMAGE_FILE_MACHINE_R10000 0x0168

#define IMAGE_FILE_MACHINE_WCEMIPSV2 0x0169

#define IMAGE_FILE_MACHINE_ALPHA 0x0184

#define IMAGE_FILE_MACHINE_SH3 0x01a2

#define IMAGE_FILE_MACHINE_SH3DSP 0x01a3

#define IMAGE_FILE_MACHINE_SH3E 0x01a4

#define IMAGE_FILE_MACHINE_SH4 0x01a6

#define IMAGE_FILE_MACHINE_SH5 0x01a8

#define IMAGE_FILE_MACHINE_ARM 0x01c0

#define IMAGE_FILE_MACHINE_THUMB 0x01c2

#define IMAGE_FILE_MACHINE_AM33 0x01d3

#define IMAGE_FILE_MACHINE_POWERPC 0x01F0

#define IMAGE_FILE_MACHINE_POWERPCFP 0x01f1

#define IMAGE_FILE_MACHINE_IA64 0x0200

#define IMAGE_FILE_MACHINE_MIPS16 0x0266

#define IMAGE_FILE_MACHINE_ALPHA64 0x0284

#define IMAGE_FILE_MACHINE_MIPSFPU 0x0366

#define IMAGE_FILE_MACHINE_MIPSFPU16 0x0466

#define IMAGE_FILE_MACHINE_AXP64 IMAGE_FILE_MACHINE_ALPHA64

#define IMAGE_FILE_MACHINE_TRICORE 0x0520

#define IMAGE_FILE_MACHINE_CEF 0x0CEF

#define IMAGE_FILE_MACHINE_EBC 0x0EBC

#define IMAGE_FILE_MACHINE_AMD64 0x8664

#define IMAGE_FILE_MACHINE_M32R 0x9041

#define IMAGE_FILE_MACHINE_CEE 0xc0ee

typedef struct _IMAGE_DATA_DIRECTORY {
      UINT VirtualAddress;
      UINT Size;
    } IMAGE_DATA_DIRECTORY,*PIMAGE_DATA_DIRECTORY;

#define IMAGE_NUMBEROF_DIRECTORY_ENTRIES 16

typedef struct _IMAGE_OPTIONAL_HEADER {

      WORD Magic;
      BYTE MajorLinkerVersion;
      BYTE MinorLinkerVersion;
      UINT SizeOfCode;
      UINT SizeOfInitializedData;
      UINT SizeOfUninitializedData;
      UINT AddressOfEntryPoint;
      UINT BaseOfCode;
      UINT BaseOfData;
      UINT ImageBase;
      UINT SectionAlignment;
      UINT FileAlignment;
      WORD MajorOperatingSystemVersion;
      WORD MinorOperatingSystemVersion;
      WORD MajorImageVersion;
      WORD MinorImageVersion;
      WORD MajorSubsystemVersion;
      WORD MinorSubsystemVersion;
      UINT Win32VersionValue;
      UINT SizeOfImage;
      UINT SizeOfHeaders;
      UINT CheckSum;
      WORD Subsystem;
      WORD DllCharacteristics;
      UINT SizeOfStackReserve;
      UINT SizeOfStackCommit;
      UINT SizeOfHeapReserve;
      UINT SizeOfHeapCommit;
      UINT LoaderFlags;
      UINT NumberOfRvaAndSizes;
      IMAGE_DATA_DIRECTORY DataDirectory[IMAGE_NUMBEROF_DIRECTORY_ENTRIES];
    } IMAGE_OPTIONAL_HEADER32,*PIMAGE_OPTIONAL_HEADER32;

typedef struct _IMAGE_NT_HEADERS {
      UINT Signature;
      IMAGE_FILE_HEADER FileHeader;
      IMAGE_OPTIONAL_HEADER32 OptionalHeader;
    } IMAGE_NT_HEADERS32,*PIMAGE_NT_HEADERS32;

#define IMAGE_SUBSYSTEM_UNKNOWN 0

#define IMAGE_SUBSYSTEM_NATIVE 1

#define IMAGE_SUBSYSTEM_WINDOWS_GUI 2

#define IMAGE_SUBSYSTEM_WINDOWS_CUI 3

#define IMAGE_SUBSYSTEM_OS2_CUI 5

#define IMAGE_SUBSYSTEM_POSIX_CUI 7

#define IMAGE_SUBSYSTEM_NATIVE_WINDOWS 8

#define IMAGE_SUBSYSTEM_WINDOWS_CE_GUI 9

#define IMAGE_SUBSYSTEM_EFI_APPLICATION 10

#define IMAGE_SUBSYSTEM_EFI_BOOT_SERVICE_DRIVER 11

#define IMAGE_SUBSYSTEM_EFI_RUNTIME_DRIVER 12

#define IMAGE_SUBSYSTEM_EFI_ROM 13

#define IMAGE_SUBSYSTEM_XBOX 14

#define IMAGE_SUBSYSTEM_WINDOWS_BOOT_APPLICATION 16

#define IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE 0x0040

#define IMAGE_DLLCHARACTERISTICS_FORCE_INTEGRITY 0x0080

#define IMAGE_DLLCHARACTERISTICS_NX_COMPAT 0x0100

#define IMAGE_DLLCHARACTERISTICS_NO_ISOLATION 0x0200

#define IMAGE_DLLCHARACTERISTICS_NO_SEH 0x0400

#define IMAGE_DLLCHARACTERISTICS_NO_BIND 0x0800

#define IMAGE_DLLCHARACTERISTICS_WDM_DRIVER 0x2000

#define IMAGE_DLLCHARACTERISTICS_TERMINAL_SERVER_AWARE 0x8000

#define IMAGE_DIRECTORY_ENTRY_EXPORT 0

#define IMAGE_DIRECTORY_ENTRY_IMPORT 1

#define IMAGE_DIRECTORY_ENTRY_RESOURCE 2

#define IMAGE_DIRECTORY_ENTRY_EXCEPTION 3

#define IMAGE_DIRECTORY_ENTRY_SECURITY 4

#define IMAGE_DIRECTORY_ENTRY_BASERELOC 5

#define IMAGE_DIRECTORY_ENTRY_DEBUG 6

#define IMAGE_DIRECTORY_ENTRY_ARCHITECTURE 7

#define IMAGE_DIRECTORY_ENTRY_GLOBALPTR 8

#define IMAGE_DIRECTORY_ENTRY_TLS 9

#define IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG 10

#define IMAGE_DIRECTORY_ENTRY_BOUND_IMPORT 11

#define IMAGE_DIRECTORY_ENTRY_IAT 12

#define IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT 13

#define IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR 14

#define IMAGE_SIZEOF_SHORT_NAME 8

typedef struct _IMAGE_SECTION_HEADER {
      BYTE Name[IMAGE_SIZEOF_SHORT_NAME];
      union {
	UINT PhysicalAddress;
	UINT VirtualSize;
      } Misc;
      UINT VirtualAddress;
      UINT SizeOfRawData;
      UINT PointerToRawData;
      UINT PointerToRelocations;
      UINT PointerToLinenumbers;
      WORD NumberOfRelocations;
      WORD NumberOfLinenumbers;
      UINT Characteristics;
    } IMAGE_SECTION_HEADER,*PIMAGE_SECTION_HEADER;

#define IMAGE_SIZEOF_SECTION_HEADER 40

#define IMAGE_SCN_TYPE_NO_PAD 0x00000008

#define IMAGE_SCN_CNT_CODE 0x00000020

#define IMAGE_SCN_CNT_INITIALIZED_DATA 0x00000040

#define IMAGE_SCN_CNT_UNINITIALIZED_DATA 0x00000080

#define IMAGE_SCN_LNK_OTHER 0x00000100

#define IMAGE_SCN_LNK_INFO 0x00000200

#define IMAGE_SCN_LNK_REMOVE 0x00000800

#define IMAGE_SCN_LNK_COMDAT 0x00001000

#define IMAGE_SCN_NO_DEFER_SPEC_EXC 0x00004000

#define IMAGE_SCN_GPREL 0x00008000

#define IMAGE_SCN_MEM_FARDATA 0x00008000

#define IMAGE_SCN_MEM_PURGEABLE 0x00020000

#define IMAGE_SCN_MEM_16BIT 0x00020000

#define IMAGE_SCN_MEM_LOCKED 0x00040000

#define IMAGE_SCN_MEM_PRELOAD 0x00080000

#define IMAGE_SCN_ALIGN_1BYTES 0x00100000

#define IMAGE_SCN_ALIGN_2BYTES 0x00200000

#define IMAGE_SCN_ALIGN_4BYTES 0x00300000

#define IMAGE_SCN_ALIGN_8BYTES 0x00400000

#define IMAGE_SCN_ALIGN_16BYTES 0x00500000

#define IMAGE_SCN_ALIGN_32BYTES 0x00600000

#define IMAGE_SCN_ALIGN_64BYTES 0x00700000

#define IMAGE_SCN_ALIGN_128BYTES 0x00800000

#define IMAGE_SCN_ALIGN_256BYTES 0x00900000

#define IMAGE_SCN_ALIGN_512BYTES 0x00A00000

#define IMAGE_SCN_ALIGN_1024BYTES 0x00B00000

#define IMAGE_SCN_ALIGN_2048BYTES 0x00C00000

#define IMAGE_SCN_ALIGN_4096BYTES 0x00D00000

#define IMAGE_SCN_ALIGN_8192BYTES 0x00E00000

#define IMAGE_SCN_ALIGN_MASK 0x00F00000

#define IMAGE_SCN_LNK_NRELOC_OVFL 0x01000000

#define IMAGE_SCN_MEM_DISCARDABLE 0x02000000

#define IMAGE_SCN_MEM_NOT_CACHED 0x04000000

#define IMAGE_SCN_MEM_NOT_PAGED 0x08000000

#define IMAGE_SCN_MEM_SHARED 0x10000000

#define IMAGE_SCN_MEM_EXECUTE 0x20000000

#define IMAGE_SCN_MEM_READ 0x40000000

#define IMAGE_SCN_MEM_WRITE 0x80000000

#define IMAGE_SCN_SCALE_INDEX 0x00000001

typedef struct _IMAGE_EXPORT_DIRECTORY {
      UINT Characteristics;
      UINT TimeDateStamp;
      WORD MajorVersion;
      WORD MinorVersion;
      UINT Name;
      UINT Base;
      UINT NumberOfFunctions;
      UINT NumberOfNames;
      UINT AddressOfFunctions;
      UINT AddressOfNames;
      UINT AddressOfNameOrdinals;
    } IMAGE_EXPORT_DIRECTORY,*PIMAGE_EXPORT_DIRECTORY;

typedef struct _IMAGE_IMPORT_BY_NAME {
      WORD Hint;
      BYTE Name[1];
    } IMAGE_IMPORT_BY_NAME,*PIMAGE_IMPORT_BY_NAME;

typedef struct _IMAGE_THUNK_DATA64 {
      union {
	ULONGLONG ForwarderString;
	ULONGLONG Function;
	ULONGLONG Ordinal;
	ULONGLONG AddressOfData;
      } u1;
    } IMAGE_THUNK_DATA64;

typedef IMAGE_THUNK_DATA64 *PIMAGE_THUNK_DATA64;

typedef struct _IMAGE_THUNK_DATA32 {
      union {
	UINT ForwarderString;
	UINT Function;
	UINT Ordinal;
	UINT AddressOfData;
      } u1;
    } IMAGE_THUNK_DATA32;

typedef IMAGE_THUNK_DATA32 *PIMAGE_THUNK_DATA32;

#define IMAGE_ORDINAL_FLAG64 0x8000000000000000

#define IMAGE_ORDINAL_FLAG32 0x80000000

#define IMAGE_ORDINAL64(Ordinal) (Ordinal & 0xffff)

#define IMAGE_ORDINAL32(Ordinal) (Ordinal & 0xffff)

#define IMAGE_SNAP_BY_ORDINAL64(Ordinal) ((Ordinal & IMAGE_ORDINAL_FLAG64)!=0)

#define IMAGE_SNAP_BY_ORDINAL32(Ordinal) ((Ordinal & IMAGE_ORDINAL_FLAG32)!=0)

typedef struct _IMAGE_IMPORT_DESCRIPTOR {
      union {
	UINT Characteristics;
	UINT OriginalFirstThunk;
      } DUMMYUNIONNAME;
      UINT TimeDateStamp;

      UINT ForwarderChain;
      UINT Name;
      UINT FirstThunk;
    } IMAGE_IMPORT_DESCRIPTOR;

typedef IMAGE_IMPORT_DESCRIPTOR UNALIGNED *PIMAGE_IMPORT_DESCRIPTOR;

typedef struct _IMAGE_RESOURCE_DIRECTORY {
      UINT Characteristics;
      UINT TimeDateStamp;
      WORD MajorVersion;
      WORD MinorVersion;
      WORD NumberOfNamedEntries;
      WORD NumberOfIdEntries;
    } IMAGE_RESOURCE_DIRECTORY,*PIMAGE_RESOURCE_DIRECTORY;

typedef struct _IMAGE_RESOURCE_DIRECTORY_ENTRY {
      union {
	struct {
	  UINT NameOffset:31;
	  UINT NameIsString:1;
	} DUMMYSTRUCTNAME;
	UINT Name;
	WORD Id;
      } DUMMYUNIONNAME;
      union {
	UINT OffsetToData;
	struct {
	  UINT OffsetToDirectory:31;
	  UINT DataIsDirectory:1;
	} DUMMYSTRUCTNAME2;
      } DUMMYUNIONNAME2;
    } IMAGE_RESOURCE_DIRECTORY_ENTRY,*PIMAGE_RESOURCE_DIRECTORY_ENTRY;

typedef struct _IMAGE_RESOURCE_DATA_ENTRY {
      UINT OffsetToData;
      UINT Size;
      UINT CodePage;
      UINT Reserved;
    } IMAGE_RESOURCE_DATA_ENTRY,*PIMAGE_RESOURCE_DATA_ENTRY;
