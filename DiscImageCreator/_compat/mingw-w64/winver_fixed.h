/**
 * This file has no copyright assigned and is placed in the Public Domain.
 * This file is part of the mingw-w64 runtime package.
 * No warranty is given; refer to the file DISCLAIMER.PD within this package.
 */
// Modified for DiscImageCreator on 2026-11-27 (JST).
// Source: winver.h; see README.md and DISCLAIMER files.
// Selected VS_FIXEDFILEINFO; DWORD -> UINT for the 32-bit on-disk fields.
#pragma once

typedef struct tagVS_FIXEDFILEINFO
  {
    UINT dwSignature;
    UINT dwStrucVersion;
    UINT dwFileVersionMS;
    UINT dwFileVersionLS;
    UINT dwProductVersionMS;
    UINT dwProductVersionLS;
    UINT dwFileFlagsMask;
    UINT dwFileFlags;
    UINT dwFileOS;
    UINT dwFileType;
    UINT dwFileSubtype;
    UINT dwFileDateMS;
    UINT dwFileDateLS;
  } VS_FIXEDFILEINFO;
