/**
 * This file is part of the mingw-w64 runtime package.
 * No warranty is given; refer to the file DISCLAIMER within this package.
 */
// Modified for DiscImageCreator on 2026-11-27 (JST).
// Source: basetsd.h; see README.md and DISCLAIMER files.
// Selected existing integer and pointer aliases; host pointer-width selection and long long adaptations. Preserve legacy __int3264 macro.
#pragma once

  typedef signed char INT8,*PINT8;
  typedef signed short INT16,*PINT16;
  typedef signed int INT32,*PINT32;
  typedef signed long long INT64,*PINT64;
  typedef unsigned char UINT8,*PUINT8;
  typedef unsigned short UINT16,*PUINT16;
  typedef unsigned int UINT32,*PUINT32;
  typedef unsigned long long UINT64,*PUINT64;

#if __SIZEOF_POINTER__ == 8
  typedef long long INT_PTR,*PINT_PTR;
  typedef unsigned long long UINT_PTR,*PUINT_PTR;
  typedef long long LONG_PTR,*PLONG_PTR;
  typedef unsigned long long ULONG_PTR,*PULONG_PTR;
#define __int3264 __int64
#else
  typedef int INT_PTR,*PINT_PTR;
  typedef unsigned int UINT_PTR,*PUINT_PTR;
  typedef long LONG_PTR,*PLONG_PTR;
  typedef unsigned long ULONG_PTR,*PULONG_PTR;
#define __int3264 __int32
#endif

  typedef ULONG_PTR DWORD_PTR,*PDWORD_PTR;
  typedef long long LONG64,*PLONG64;
  typedef unsigned long long ULONG64,*PULONG64;
  typedef unsigned long long DWORD64,*PDWORD64;
