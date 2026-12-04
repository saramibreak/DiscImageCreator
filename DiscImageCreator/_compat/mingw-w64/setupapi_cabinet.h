/**
 * This file has no copyright assigned and is placed in the Public Domain.
 * This file is part of the mingw-w64 runtime package.
 * No warranty is given; refer to the file DISCLAIMER.PD within this package.
 */
// Modified for DiscImageCreator on 2026-11-27 (JST).
// Source: setupapi.h; see README.md and DISCLAIMER files.
// Selected ANSI CAB declarations/constants. Preserve Unix path capacity and native DWORD ABI. Preserve the callback enum types and two nonmatching DIC notification values.
#pragma once

// Adapt upstream constants to the existing DIC callback enums.
// FILEEXTRACTED and NEEDNEWCABINET retain the legacy DIC values (reversed in upstream).
enum {
    SPFILENOTIFY_CABINETINFO = 0x00000010,
    SPFILENOTIFY_FILEINCABINET = 0x00000011,
    SPFILENOTIFY_FILEEXTRACTED = 0x0012,
    SPFILENOTIFY_NEEDNEWCABINET = 0x0013,
    SPFILENOTIFY_FILEOPDELAYED = 0x00000014
};

enum {
    FILEOP_ABORT = 0,
    FILEOP_DOIT = 1,
    FILEOP_SKIP = 2
};

typedef struct _FILE_IN_CABINET_INFO_A {
    PCSTR NameInCabinet;
    DWORD FileSize;
    DWORD Win32Error;
    WORD DosDate;
    WORD DosTime;
    WORD DosAttribs;
    CHAR FullTargetName[_MAX_PATH];
  } FILE_IN_CABINET_INFO_A,*PFILE_IN_CABINET_INFO_A;

typedef struct _FILEPATHS_A {
    PCSTR Target;
    PCSTR Source;
    UINT Win32Error;
    DWORD Flags;
  } FILEPATHS_A,*PFILEPATHS_A;
