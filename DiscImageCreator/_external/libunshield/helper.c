#define _BSD_SOURCE 1
#define _DEFAULT_SOURCE 1
#include "internal.h"
#include "converter.h"
#include "log.h"
#include <sys/types.h>
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>

#ifdef _WIN32
  #define realpath(N,R) _fullpath((R),(N),_MAX_PATH)
  #include <direct.h>
  #ifndef PATH_MAX
    #define PATH_MAX _MAX_PATH
  #endif
#else
  #include <limits.h>
#endif

#define VERBOSE 0

#if defined(_MSC_VER)
  #define snprintf _snprintf
  #define vsnprintf _vsnprintf
  #define strcasecmp _stricmp
  #define strncasecmp _strnicmp
#endif

long int unshield_get_path_max(Unshield* unshield)
{
#ifdef PATH_MAX
    return PATH_MAX;
#else
    long int path_max = pathconf(unshield->filename_pattern, _PC_PATH_MAX);
    if (path_max <= 0)
      path_max = 4096;
    return path_max;
#endif
}

char *unshield_get_base_directory_name(Unshield *unshield) {
    long int path_max = unshield_get_path_max(unshield);
    char *p = unshield_get_last_path_separator(unshield->filename_pattern);
    char *dirname = malloc(path_max);

    if (p) {
        UNSHIELD_ASSERT((unsigned int) (p - unshield->filename_pattern) < path_max);
        strncpy(dirname, unshield->filename_pattern, path_max - 1);
        /* Keep the separator of a root directory. */
        if (p == unshield->filename_pattern || p[-1] == ':')
            p++;
        dirname[(p - unshield->filename_pattern)] = 0;
    } else
        strcpy(dirname, ".");

    return dirname;
}


static char* get_filename(Unshield* unshield, int index, const char* suffix) {
    if (unshield && unshield->filename_pattern)
    {
        long path_max = unshield_get_path_max(unshield);
        char* filename  = malloc(path_max);

        if (filename == NULL) {
            unshield_error("Unable to allocate memory.\n");
            goto exit;
        }

        if (snprintf(filename, path_max, unshield->filename_pattern, index, suffix) >= path_max) {
            unshield_error("Pathname exceeds system limits.\n");
            goto exit;
        }

    exit:
        return filename;
    }

    return NULL;
}


/** The cabinet file was found but has no list of files, and there is no header file */
void unshield_report_missing_header(Unshield* unshield, int index)
{
  char* cabinet = get_filename(unshield, index, CABINET_SUFFIX);
  char* header = get_filename(unshield, index, HEADER_SUFFIX);

  if (cabinet && header)
  {
    char* p = unshield_get_last_path_separator(header);

    unshield_error("%s does not contain the list of files. It is normally in %s, "
        "which was not found in the same directory.", cabinet, p ? p + 1 : header);
  }

  free(cabinet);
  free(header);
}

FILE* unshield_fopen_for_reading(Unshield* unshield, int index, const char* suffix)
{
  if (unshield && unshield->setup)
    return unshield_setup_fopen_for_reading(unshield->setup, index, suffix);

  if (unshield && unshield->filename_pattern)
  {
    FILE* result = NULL;
    char* filename = get_filename(unshield, index, suffix);
    char* dirname = unshield_get_base_directory_name(unshield);
    const char *q;
    struct dirent *dent = NULL;
    DIR *sourcedir = NULL;
    long int path_max = unshield_get_path_max(unshield);

    q=unshield_get_last_path_separator(filename);
    if (q)
      q++;
    else
      q=filename;

    sourcedir = unshield_opendir(unshield, dirname);
    /* Search for the File case independent */
    if (sourcedir)
    {
      for (dent=unshield_readdir(unshield, sourcedir);dent;
           dent=unshield_readdir(unshield, sourcedir))
      {
        if (!(strcasecmp(q, dent->d_name)))
        {
          /*unshield_trace("Found match %s\n",dent->d_name);*/
          break;
        }
      }
      
      if (dent == NULL)
      {
        unshield_trace("File %s not found even case insensitive\n",filename);
        goto exit;
      }
      else
        if(snprintf(filename, path_max, "%s/%s", dirname, dent->d_name)>=path_max)
        {
          unshield_error("Pathname exceeds system limits.\n");
          goto exit;
        }
    }
    else
      unshield_trace("Could not open directory %s error %s\n", dirname, strerror(errno));

#if VERBOSE
    unshield_trace("Opening file '%s'", filename);
#endif
    result = unshield_fopen(unshield, filename, "rb");

exit:
    if (sourcedir)
      unshield_closedir(unshield, sourcedir);
    free(filename);
    free(dirname);
    return result;
  }

  return NULL;
}

long long unshield_fsize(Unshield* unshield, FILE* file)
{
  long long result;
  long long previous = unshield_ftell(unshield, file);
  unshield_fseek(unshield, file, 0L, SEEK_END);
  result = unshield_ftell(unshield, file);
  unshield_fseek(unshield, file, previous, SEEK_SET);
  return result;
}

bool unshield_read_common_header(uint8_t** buffer, CommonHeader* common)
{
  uint8_t* p = *buffer;
  common->signature              = READ_UINT32(p); p += 4;

  if (CAB_SIGNATURE != common->signature)
  {
    unshield_error("Invalid file signature");

    if (MSCF_SIGNATURE == common->signature)
      unshield_warning("Found Microsoft Cabinet header. Use cabextract (https://www.cabextract.org.uk/) to unpack this file.");

    return false;
  }

  common->version                = READ_UINT32(p); p += 4;
  common->volume_info            = READ_UINT32(p); p += 4;
  common->cab_descriptor_offset  = READ_UINT32(p); p += 4;
  common->cab_descriptor_size    = READ_UINT32(p); p += 4;

#if VERBOSE
  unshield_trace("Common header: %08x %08x %08x %08x",
      common->version, 
      common->volume_info, 
      common->cab_descriptor_offset, 
      common->cab_descriptor_size);
#endif

  *buffer = p;
  return true;
}

/**
  Get pointer at cab descriptor + offset
  */
uint8_t* unshield_header_get_buffer_checked(Header* header, uint64_t offset,
                                            size_t need)
{
  uint64_t start;

  if (!header || !header->data)
    return NULL;

  start = (uint64_t)header->common.cab_descriptor_offset + offset;

  if (start > (uint64_t)header->size ||
      (uint64_t)need > (uint64_t)header->size - start)
    return NULL;

  return header->data + start;
}

uint8_t* unshield_header_get_buffer(Header* header, uint32_t offset)
{
  if (!offset)
    return NULL;

  return unshield_header_get_buffer_checked(header, offset, 1);
}

/**
 Returns the last path separator in a filesystem path
 */
char *unshield_get_last_path_separator(char *path)
{
  char *p = strrchr(path, '/');

#ifdef WIN32
  char *pbs = strrchr(path, '\\');

  if (NULL != pbs && (NULL == p || pbs > p))
    return pbs;
#endif

  return p;
}

static int unshield_strlen_utf16(const uint16_t* utf16)
{
  const uint16_t* current = utf16;
  while (*current++)
    ;
  return current - utf16;
}


static StringBuffer* unshield_add_string_buffer(Header* header)
{
  StringBuffer* result = NEW1(StringBuffer);
  result->next = header->string_buffer;
  return header->string_buffer = result;
}


static const char* unshield_utf16_to_utf8(Header* header, const uint16_t* utf16)
{
  StringBuffer* string_buffer = unshield_add_string_buffer(header); 
  int length = unshield_strlen_utf16(utf16);
  int buffer_size = 3 * length + 1;
  char* target = string_buffer->string = NEW(char, buffer_size);
  /* unshield_strlen_utf16() has already advanced past the terminator,
     so "length" counts the terminating zero as well.  Passing length + 1
     made utf16_to_utf8() read one code unit past the end of a string that
     was stored right at the end of the header buffer. */
  utf16_to_utf8(
      utf16, length,
      (utf8_t*)target, buffer_size);
  return string_buffer->string;
}

const char* unshield_get_utf8_string(Header* header, const void* buffer)
{
  if (header->major_version >= 17 && buffer != NULL)
  {
    return unshield_utf16_to_utf8(header, (const uint16_t*)buffer);
  }
  else
  {
    return (const char*)buffer;
  }
}

/**
  Get string at cab descriptor offset + string offset
 */
const char* unshield_header_get_string(Header* header, uint32_t offset)
{
  uint8_t* p = unshield_header_get_buffer(header, offset);
  uint64_t start, available;

  if (!p)
    return NULL;

  start = (uint64_t)(p - header->data);
  available = (uint64_t)header->size - start;

  if (header->major_version >= 17)
  {
    const uint16_t* utf16 = (const uint16_t*)p;
    uint64_t i, max = available / 2;

    for (i = 0; i < max; i++)
    {
      if (!utf16[i])
        return unshield_get_utf8_string(header, utf16);
    }

    return NULL;
  }

  /* Terminated if any NUL follows; do not scan the string for every reference */
  if (start >= header->string_end)
    return NULL;

  return unshield_get_utf8_string(header, p);
}

/*
 * Add a relative path from the cabinet to path, one component at a time. Each
 * must exist. Upper and lower case may differ, but an exact match is preferred.
 */
static bool append_path(Unshield* unshield, char* path, size_t path_max, const char* relative)
{
  while (*relative)
  {
    size_t length = strcspn(relative, "/\\");

    if (length > 0 && !(length == 1 && relative[0] == '.'))
    {
      size_t path_length = strlen(path);
      struct dirent* entry;
      bool is_found = false;
      void* directory;

      /* Do not let a cabinet refer to files in other places. */
      if ((length == 2 && relative[0] == '.' && relative[1] == '.') || memchr(relative, ':', length))
      {
        unshield_error("Refusing the path '%s' of a file next to the cabinet", relative);
        return false;
      }

      if (path_length + 1 + length + 1 > path_max)
        return false;

      directory = unshield_opendir(unshield, path);
      if (!directory)
        return false;

      while ((entry = unshield_readdir(unshield, directory)) != NULL)
      {
        bool is_exact;

        if (strlen(entry->d_name) != length || strncasecmp(entry->d_name, relative, length) != 0)
          continue;

        is_exact = strncmp(entry->d_name, relative, length) == 0;
        if (!is_found || is_exact)
        {
          path[path_length] = '/';
          memcpy(path + path_length + 1, entry->d_name, length + 1);
          is_found = true;
        }
        if (is_exact)
          break;
      }

      unshield_closedir(unshield, directory);
      if (!is_found)
        return false;
    }

    relative += length;
    if (*relative)
      ++relative;
  }

  return true;
}

/* start is relative to the directory of the cabinet, folder may be NULL */
static FILE* fopen_below(Unshield* unshield, const char* start, const char* folder, const char* directory, const char* name)
{
  size_t path_max = (size_t)unshield_get_path_max(unshield);
  char* base = unshield_get_base_directory_name(unshield);
  char* path = malloc(path_max);
  FILE* result = NULL;

  if (base && path && strlen(base) + strlen(start) < path_max)
  {
    strcpy(path, base);
    strcat(path, start);
    if ((!folder || append_path(unshield, path, path_max, folder)) &&
        append_path(unshield, path, path_max, directory) &&
        append_path(unshield, path, path_max, name))
    {
      unshield_trace("Opening file '%s'", path);
      result = unshield_fopen(unshield, path, "rb");
    }
  }

  free(path);
  free(base);
  return result;
}

/* folder may be NULL. It can start with one "..", if the cabinet is in a directory of its own on the disc. */
FILE* unshield_fopen_next_to_cabinet(Unshield* unshield, const char* folder, const char* directory, const char* name)
{
  if (folder && folder[0] == '.' && folder[1] == '.' &&
      (folder[2] == '\0' || folder[2] == '/' || folder[2] == '\\'))
    return fopen_below(unshield, "/..", folder + 2, directory, name);

  return fopen_below(unshield, "", folder, directory, name);
}

/* folder is from the root of the disc, which is where the cabinet is, or one directory up */
FILE* unshield_fopen_on_disc(Unshield* unshield, const char* folder, const char* name)
{
  FILE* file = fopen_below(unshield, "", folder, "", name);
  return file ? file : fopen_below(unshield, "/..", folder, "", name);
}

/**
  Based on MIT Wine code and DosDateTimeToFileTime() MSDN documentation
 */
bool unshield_dos_to_tm(uint16_t dos_date, uint16_t dos_time, struct tm* tm)
{
  static const int month_days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  int year, days;

  memset(tm, 0, sizeof(*tm));
  tm->tm_isdst = -1;
  tm->tm_year = (dos_date >> 9) + 80;
  tm->tm_mon = ((dos_date >> 5) & 0x0f) - 1;
  tm->tm_mday = dos_date & 0x1f;
  tm->tm_hour = dos_time >> 11;
  tm->tm_min = (dos_time >> 5) & 0x3f;
  tm->tm_sec = (dos_time & 0x1f) * 2;

  if (tm->tm_mon < 0 || tm->tm_mon > 11 ||
      tm->tm_hour > 23 || tm->tm_min > 59 || tm->tm_sec > 59)
    return false;

  year = tm->tm_year + 1900;
  days = month_days[tm->tm_mon];
  if (tm->tm_mon == 1 && year % 4 == 0 && (year % 100 != 0 || year % 400 == 0))
    days++;
  return tm->tm_mday >= 1 && tm->tm_mday <= days;
}
