#ifndef __unshield_h__
#define __unshield_h__

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <time.h>
#include <stdint.h>

#define UNSHIELD_LOG_LEVEL_LOWEST    0

#define UNSHIELD_LOG_LEVEL_ERROR     1
#define UNSHIELD_LOG_LEVEL_WARNING   2
#define UNSHIELD_LOG_LEVEL_TRACE     3

#define UNSHIELD_LOG_LEVEL_HIGHEST   4

#ifdef NDEBUG
#undef NDEBUG
#include <assert.h>
#define UNSHIELD_ASSERT(x) assert(x)
#define NDEBUG
#else
#include <assert.h>
#define UNSHIELD_ASSERT(x) assert(x)
#endif

#ifdef __cplusplus
extern "C" {
#endif

#include "libunshield_export.h"

typedef struct _Unshield Unshield;


/*
   Logging
 */

#define UNSHIELD_LOG_LEVEL_LOWEST    0

#define UNSHIELD_LOG_LEVEL_ERROR     1
#define UNSHIELD_LOG_LEVEL_WARNING   2
#define UNSHIELD_LOG_LEVEL_TRACE     3

#define UNSHIELD_LOG_LEVEL_HIGHEST   4

typedef void (UnshieldLogCallback)(void* userdata, int level, const char* file, int line, const char* format, va_list ap);
UNSHIELD_API void unshield_set_log_level(int level);
UNSHIELD_API void unshield_set_log_handler(UnshieldLogCallback* handler, void* userdata);

/*
   Open/close functions
 */

UNSHIELD_API Unshield* unshield_open(const char* filename);
UNSHIELD_API Unshield* unshield_open_force_version(const char* filename, int version);
UNSHIELD_API void unshield_close(Unshield* unshield);

typedef struct
{
    void *(*fopen)(const char *filename, const char *modes, void *userdata);
    int (*fseek)(void *file, long int offset, int whence, void *userdata);
    long int (*ftell)(void *file, void *userdata);
    size_t (*fread)(void *ptr, size_t size, size_t n, void *file, void *userdata);
    size_t (*fwrite)(const void *ptr, size_t size, size_t n, void *file, void *userdata);
    int (*fclose)(void *file, void *userdata);
    void *(*opendir)(const char *name, void *userdata);
    int (*closedir)(void *dir, void *userdata);
    struct dirent* (*readdir)(void *dir, void *userdata);
} UnshieldIoCallbacks;

UNSHIELD_API Unshield* unshield_open2(const char* filename, const UnshieldIoCallbacks* callbacks, void* userdata);
UNSHIELD_API Unshield* unshield_open2_force_version(const char* filename, int version, const UnshieldIoCallbacks* callbacks, void* userdata);

/*
   Component functions
 */

typedef struct
{
  const char* name;
  unsigned file_group_count;
  const char** file_group_names;
} UnshieldComponent;

UNSHIELD_API int         unshield_component_count    (Unshield* unshield);
UNSHIELD_API const char* unshield_component_name     (Unshield* unshield, int index);

/*
   File group functions
 */

typedef struct
{
  const char* name;
  int first_file;
  int last_file;
} UnshieldFileGroup;

UNSHIELD_API int                 unshield_file_group_count (Unshield* unshield);
UNSHIELD_API UnshieldFileGroup*  unshield_file_group_get   (Unshield* unshield, int index);
UNSHIELD_API UnshieldFileGroup*  unshield_file_group_find  (Unshield* unshield, const char* name);
UNSHIELD_API const char*         unshield_file_group_name  (Unshield* unshield, int index);

/*
   Directory functions
 */

UNSHIELD_API int         unshield_directory_count    (Unshield* unshield);
UNSHIELD_API const char* unshield_directory_name     (Unshield* unshield, int index);

/*
   File functions
 */

/** Bit masks returned by unshield_file_flags_raw(). */
#define UNSHIELD_FILE_SPLIT       1U  /**< File spans multiple cabinet volumes. */
#define UNSHIELD_FILE_OBFUSCATED  2U  /**< File data is obfuscated. */
#define UNSHIELD_FILE_COMPRESSED  4U  /**< File data is compressed. */
#define UNSHIELD_FILE_INVALID     8U  /**< File entry is invalid. */

UNSHIELD_API int         unshield_file_count         (Unshield* unshield);
UNSHIELD_API const char* unshield_file_name          (Unshield* unshield, int index);
UNSHIELD_API bool        unshield_file_is_valid      (Unshield* unshield, int index);
UNSHIELD_API bool        unshield_file_save          (Unshield* unshield, int index, const char* filename);
UNSHIELD_API int         unshield_file_directory     (Unshield* unshield, int index);
UNSHIELD_API size_t      unshield_file_size          (Unshield* unshield, int index);
/** Modification date and time, or false if the file has none. It is local time without
    a time zone, as in zip files. tm_wday and tm_yday are not set, and tm_isdst is -1. */
UNSHIELD_API bool        unshield_file_date          (Unshield* unshield, int index, struct tm* date);
UNSHIELD_API uint64_t    unshield_file_size_compressed(Unshield* unshield, int index);
/** Raw file flags (UNSHIELD_FILE_* bits), or 0 if the index is invalid. */
UNSHIELD_API uint16_t    unshield_file_flags_raw      (Unshield* unshield, int index);

/** For investigation of compressed data */
UNSHIELD_API bool unshield_file_save_raw(Unshield* unshield, int index, const char* filename);

/** Maybe it's just gzip without size? */
UNSHIELD_API bool unshield_file_save_old(Unshield* unshield, int index, const char* filename);

/** Detect if the files need unshield_file_save_old() rather than unshield_file_save(),
    because of old compression or because they are stored outside the cabinet.
    Returns false if it cannot be determined. */
UNSHIELD_API bool unshield_is_old_compression(Unshield* unshield);

/** Deobfuscate a buffer. Seed is 0 at file start */
UNSHIELD_API void unshield_deobfuscate(unsigned char* buffer, size_t size, unsigned* seed);

/** Is the archive Unicode-capable? */
UNSHIELD_API bool unshield_is_unicode(Unshield* unshield);

/** Does the archive have a checksum of each file? They are verified by unshield_file_save(),
    but not by unshield_file_save_old() and unshield_file_save_raw(). */
UNSHIELD_API bool unshield_has_checksums(Unshield* unshield);

#ifdef __cplusplus
}
#endif

  
#endif

