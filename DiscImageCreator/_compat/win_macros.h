#pragma once

// Common integer and memory macros (WinDef.h, WinNT.h, WinBase.h).
// Internal compatibility header; use defineForLinux.h as the public entry point.

#include "reactos/minwindef_macros.h"

// Native implementation: the parameter is not modified.
#define UNREFERENCED_PARAMETER(P) static_cast<void>(P)

#include "mingw-w64/winnt_memory.h"

#include "mingw-w64/handleapi_values.h"

// from WinBase.h
#define FillMemory RtlFillMemory
#define ZeroMemory RtlZeroMemory
