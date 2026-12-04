#pragma once

#include "reactos/tchar_ansi.h"
#include "mingw-w64/tchar_ansi_extra.h"

// Remaining legacy/native mappings; retained pending a full-source usage audit.
#define _vtscanf        vscanf
#define _vftscanf       vfscanf
#define _vstscanf       vsscanf
#define _puttc_nolock    _fputc_nolock
#define _tcstold_l    _strtold_l
#define _tcscnlen_l(_String, _Max_count, _Locale) strnlen((_String), (_Max_count))
