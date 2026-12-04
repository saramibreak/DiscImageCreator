#pragma once

// Path limits and CRT compatibility aliases.
// Internal compatibility header; use defineForLinux.h as the public entry point.

#define NAME_NEEDED_SPACE 256

// from stdlib.h
#define _MAX_PATH   PATH_MAX
#define _MAX_DRIVE  NAME_NEEDED_SPACE
#define _MAX_DIR    NAME_NEEDED_SPACE
#define _MAX_FNAME  NAME_NEEDED_SPACE
#define _MAX_EXT    NAME_NEEDED_SPACE

#include "native_headers.h"

#define __wchar_t wchar_t

#define _stricmp strcasecmp
#define _strnicmp strncasecmp

#define NO_ERROR 0L

