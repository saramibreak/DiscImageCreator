#ifdef _WIN32
#include "unshield_config_win32.h"
#elif defined(__linux__)
#include "unshield_config_linux.h"
#elif defined(__APPLE__) && defined(__MACH__)
#include "unshield_config_macos.h"
#endif