#pragma once

// Base types, pointer types and native character types.
// Internal compatibility header; use defineForLinux.h as the public entry point.

#include "mingw-w64/basetsd_types.h"

#include "mingw-w64/winnls_codes.h"

// from WinDef.h
#if defined(__linux__)
typedef unsigned long ULONG;
#elif defined(__APPLE__) && defined(__MACH__)
#include <CoreFoundation/CFPlugInCOM.h>
#endif
#include "reactos/minwindef_types.h"
#include "reactos/windef_types.h"

// WTypes.h
 typedef double DOUBLE;

#include "mingw-w64/winnt_names.h"

#define UNALIGNED
#define UNALIGNED64

#define VOID void
typedef void *PVOID;
typedef char CHAR;
typedef short SHORT;
typedef long LONG;

typedef wchar_t WCHAR;    // Native wchar_t (normally 32-bit on Unix).
#include "mingw-w64/winnt_string_types.h"

#include "mingw-w64/winnt_ansi_types.h"

typedef void *HANDLE;

#include "mingw-w64/winnt_integer.h"
