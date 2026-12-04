#pragma once

#if defined (__linux__) || defined (__MACH__)
#define _snprintf    snprintf

#include "win_types.h"
#include "win_macros.h"
#include "mingw-w64/winnt_pe.h"
#include "mingw-w64/winver_fixed.h"
#include "win_tchar.h"
#include "mingw-w64/guiddef_types.h"
#include "win_scsi.h"
#include "win_optical.h"
#include "win_crt.h"
#include "win_ioctl.h"
#include "win_file.h"

#endif

#include "win_setupapi.h"
#include "win_find.h"

#ifdef UNICODE
#define _tcscasestr strcasestrW
#else
#define _tcscasestr strcasestr
#endif
