/**
 * This file is part of the mingw-w64 runtime package.
 * No warranty is given; refer to the file DISCLAIMER within this package.
 */
// Modified for DiscImageCreator on 2026-11-27 (JST).
// Source: winnt.h; see README.md and DISCLAIMER files.
// Selected 64-bit types and unions; keep MIDL_PASS condition and fixed-width halves; BOOLEAN aliases.
#pragma once

  typedef long long LONGLONG;
  typedef unsigned long long ULONGLONG;


#if defined(MIDL_PASS)
typedef struct _LARGE_INTEGER {
#else
  typedef union _LARGE_INTEGER {
    struct {
      UINT LowPart;
      INT HighPart;
    } DUMMYSTRUCTNAME;
    struct {
      UINT LowPart;
      INT HighPart;
    } u;
#endif
    LONGLONG QuadPart;
  } LARGE_INTEGER;

  typedef LARGE_INTEGER *PLARGE_INTEGER;

#if defined(MIDL_PASS)
  typedef struct _ULARGE_INTEGER {
#else
  typedef union _ULARGE_INTEGER {
    struct {
      UINT LowPart;
      UINT HighPart;
    } DUMMYSTRUCTNAME;
    struct {
      UINT LowPart;
      UINT HighPart;
    } u;
#endif
    ULONGLONG QuadPart;
  } ULARGE_INTEGER;

  typedef ULARGE_INTEGER *PULARGE_INTEGER;


  typedef BYTE BOOLEAN;
  typedef BOOLEAN *PBOOLEAN;
