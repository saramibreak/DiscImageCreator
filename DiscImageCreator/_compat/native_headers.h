#pragma once

// Original standard library and OS-specific includes.
// Internal compatibility header; use defineForLinux.h as the public entry point.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include <time.h>
#include <errno.h>
#include <pthread.h>

#include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <sys/statvfs.h>
#if defined(__linux__)
#include <linux/cdrom.h>
#include <linux/fs.h>
#include <linux/iso_fs.h>
#include <linux/mmc/ioctl.h>
#include <scsi/scsi.h>
#include <scsi/sg.h>
#elif defined(__APPLE__) && defined(__MACH__)
#include <CoreFoundation/CFPlugIn.h>
#include <CoreFoundation/CFUUID.h>
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOBSD.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/scsi/SCSITaskLib.h>
#include <IOKit/storage/IOStorageDeviceCharacteristics.h>
#include <sys/disk.h>
#define ENUM_DYLD_BOOL 1
#include <mach-o/dyld.h>
#endif
#include <wchar.h>
#include <locale.h>
#include <libgen.h>
#include <termios.h>

