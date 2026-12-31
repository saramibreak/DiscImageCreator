/*
   Read the cabinets in a single-file InstallShield setup.exe, without
   unpacking them first.

   After the last section of the program there is a list of files. Each has a
   name, a path, a version and a decimal size, all NUL-terminated, followed by
   the contents of the file. The text is either in an ANSI code page or in
   UTF-16LE. In the latter case the list starts with a 32-bit file count.
 */
#include "internal.h"
#include "cabfile.h"
#include "log.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SECTIONS      96
#define MAX_FILES         65535
#define MAX_FIELD         520             /* characters */
#define MAX_RECORD        (4 * 2 * MAX_FIELD)
#define MAX_TEXT          (6 * MAX_FIELD) /* see get_field() */
#define MAX_SIZE          0xffffffffu     /* Windows cannot run larger programs */

typedef struct
{
  char*    directory;     /* "" or ends with a separator */
  char*    name;
  uint64_t offset;
  uint64_t size;
} SetupFile;

struct _UnshieldSetup
{
  const UnshieldIoCallbacks* io_callbacks;  /* the callbacks that read setup.exe */
  void*      io_userdata;
  char*      filename;
  SetupFile* files;       /* InstallShield cabinets and headers only */
  unsigned   file_count;
  unsigned   file_available;
  const SetupFile* first; /* first volume or header of the cabinet set */
  bool       has_msi;
  bool       truncated;
};

/* An open file: a part of setup.exe, or any other file (for output) */
typedef struct
{
  void*    file;
  bool     embedded;
  uint64_t offset;
  uint64_t size;
  uint64_t position;
} SetupHandle;

/*
   Text helpers
 */

static int lower(int c)
{
  return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c;
}

static bool equal_text(const char* a, const char* b, size_t length)
{
  size_t i;

  for (i = 0; i < length; i++)
  {
    if (lower((unsigned char)a[i]) != lower((unsigned char)b[i]))
      return false;
    if (!a[i])
      break;
  }

  return true;
}

static bool has_suffix(const char* name, const char* suffix)
{
  size_t a = strlen(name), b = strlen(suffix);
  return a >= b && equal_text(name + a - b, suffix, b);
}

/** Length of the cabinet name without volume number and suffix, if this is a first volume, else 0 */
static size_t get_prefix_length(const char* name)
{
  size_t length = strlen(name);

  if (length < 6 || !(has_suffix(name, "1.cab") || has_suffix(name, "1.hdr")))
    return 0;

  length -= 5;
  return name[length - 1] >= '0' && name[length - 1] <= '9' ? 0 : length;
}

static bool is_same_set(const SetupFile* a, const SetupFile* b)
{
  size_t length = get_prefix_length(a->name);

  return length == get_prefix_length(b->name) &&
    equal_text(a->name, b->name, length) &&
    equal_text(a->directory, b->directory, (size_t)-1);
}

/*
   Reading setup.exe
 */

/** The offset can be larger than a long int, which has 32 bits on Windows */
static bool seek_to(const UnshieldSetup* self, void* file, uint64_t offset)
{
  int whence = SEEK_SET;

  do
  {
    long int step = offset > LONG_MAX ? LONG_MAX : (long int)offset;

    if (0 != self->io_callbacks->fseek(file, step, whence, self->io_userdata))
      return false;

    offset -= (uint64_t)step;
    whence = SEEK_CUR;
  }
  while (offset);

  return true;
}

static size_t read_at(const UnshieldSetup* self, void* file, uint64_t offset, void* buffer, size_t size)
{
  if (!seek_to(self, file, offset))
    return 0;

  return self->io_callbacks->fread(buffer, 1, size, file, self->io_userdata);
}

/** Find the end of the last section of the program. Returns 0 if this is not a Windows program. */
static uint64_t find_end_of_program(const UnshieldSetup* self, void* file)
{
  uint8_t buffer[64];
  uint64_t section, end = 0;
  unsigned i, count;

  if (sizeof(buffer) != read_at(self, file, 0, buffer, sizeof(buffer)) ||
      buffer[0] != 'M' || buffer[1] != 'Z')
    return 0;

  section = READ_UINT32(buffer + 60);
  if (24 != read_at(self, file, section, buffer, 24) || 0 != memcmp(buffer, "PE\0\0", 4))
    return 0;

  count = READ_UINT16(buffer + 6);
  section += 24 + READ_UINT16(buffer + 20);
  if (count > MAX_SECTIONS)
    return 0;

  for (i = 0; i < count; i++, section += 40)
  {
    uint64_t size, section_end;

    if (40 != read_at(self, file, section, buffer, 40))
      return 0;

    size = READ_UINT32(buffer + 16);
    section_end = size + READ_UINT32(buffer + 20);
    if (size && section_end > end)
      end = section_end;
  }

  return end;
}

/** Get a NUL-terminated text of up to MAX_TEXT bytes. Other characters than printable ASCII become <hex>. */
static bool get_field(const uint8_t* buffer, size_t size, size_t* position, unsigned width, char* text)
{
  size_t length = 0;
  unsigned i;

  for (i = 0; i < MAX_FIELD && size - *position >= width; i++)
  {
    unsigned c = buffer[*position];

    if (width == 2)
      c |= (unsigned)buffer[*position + 1] << 8;
    *position += width;

    if (!c)
    {
      text[length] = '\0';
      return true;
    }

    if (c >= 0x20 && c < 0x7f)
      text[length++] = (char)c;
    else
    {
      static const char digits[] = "0123456789abcdef";

      text[length++] = '<';
      text[length++] = digits[c >> 12 & 15];
      text[length++] = digits[c >> 8 & 15];
      text[length++] = digits[c >> 4 & 15];
      text[length++] = digits[c & 15];
      text[length++] = '>';
    }
  }

  return false;
}

static bool get_size(const char* text, uint64_t* size)
{
  unsigned i;

  *size = 0;
  for (i = 0; text[i] >= '0' && text[i] <= '9' && i < 15; i++)
    *size = *size * 10 + (uint64_t)(text[i] - '0');

  return i > 0 && !text[i];
}

static bool add_file(UnshieldSetup* self, const char* path, const char* name, uint64_t offset, uint64_t size)
{
  SetupFile* file;
  size_t length = strlen(path);

  while (length > 0 && path[length - 1] != '\\' && path[length - 1] != '/')
    length--;

  if (self->file_count == self->file_available)
  {
    unsigned available = self->file_available ? self->file_available * 2 : 16;
    SetupFile* files = realloc(self->files, available * sizeof(SetupFile));
    if (!files)
      return false;
    self->files = files;
    self->file_available = available;
  }

  file = &self->files[self->file_count];
  file->offset = offset;
  file->size = size;
  file->name = strdup(name);
  file->directory = NEW(char, length + 1);
  if (!file->name || !file->directory)
  {
    FREE(file->name);
    FREE(file->directory);
    return false;
  }
  memcpy(file->directory, path, length);
  self->file_count++;
  return true;
}

/** Read the list of files. Returns the number of files, or -1 if out of memory. */
static int read_list(UnshieldSetup* self, void* file, uint64_t offset, unsigned width, unsigned max_count)
{
  uint8_t buffer[MAX_RECORD];
  char name[MAX_TEXT], path[MAX_TEXT], version[MAX_TEXT], size_text[MAX_TEXT];
  unsigned count;

  for (count = 0; count < max_count; count++)
  {
    size_t position = 0;
    size_t bytes = read_at(self, file, offset, buffer, sizeof(buffer));
    uint64_t size;

    /* Anything else after the list, such as a digital signature, also ends it */
    if (!get_field(buffer, bytes, &position, width, name) || !name[0] ||
        !get_field(buffer, bytes, &position, width, path) || !path[0] ||
        !get_field(buffer, bytes, &position, width, version) ||
        !get_field(buffer, bytes, &position, width, size_text) ||
        !get_size(size_text, &size))
      break;

    offset += position;

    if (size > MAX_SIZE)
    {
      unshield_error("%s: %s has a size of %s bytes, which is not supported", self->filename, path, size_text);
      return (int)count + 1;
    }

    /* This also works for files that are too large for ftell() */
    if (size && 1 != read_at(self, file, offset + size - 1, buffer, 1))
    {
      unshield_error("%s: %s should have %s bytes but the file ends before that. It may be truncated.",
          self->filename, path, size_text);
      self->truncated = true;
      return (int)count + 1;
    }

    if (has_suffix(name, ".msi"))
      self->has_msi = true;

    if (size >= COMMON_HEADER_SIZE && size <= LONG_MAX &&
        (has_suffix(name, ".cab") || has_suffix(name, ".hdr")) &&
        4 == read_at(self, file, offset, buffer, 4) &&
        READ_UINT32(buffer) == CAB_SIGNATURE &&
        !add_file(self, path, name, offset, size))
      return -1;

    offset += size;
  }

  return (int)count;
}

/** Select the cabinet set to open. There must be exactly one. */
static bool select_set(UnshieldSetup* self)
{
  unsigned i;

  for (i = 0; i < self->file_count; i++)
  {
    const SetupFile* file = &self->files[i];

    if (!get_prefix_length(file->name))
      continue;

    if (!self->first)
      self->first = file;
    else if (!is_same_set(file, self->first))
    {
      unshield_error("%s contains several cabinet sets, which is not supported: %s%s and %s%s",
          self->filename, self->first->directory, self->first->name, file->directory, file->name);
      return false;
    }
  }

  if (!self->first)
  {
    unshield_error("%s contains no InstallShield cabinets%s", self->filename,
        self->truncated ? " before the place where it is truncated" : "");
    if (self->has_msi)
      unshield_error("%s contains an MSI file. Unpack the installer with another tool, and the MSI file with msiextract.",
          self->filename);
  }

  return self->first != NULL;
}

/*
   Callbacks that are used instead of the original ones
 */

static SetupHandle* new_handle(const UnshieldSetup* self, const char* filename, const char* modes)
{
  SetupHandle* handle = NEW1(SetupHandle);

  if (handle)
  {
    handle->file = self->io_callbacks->fopen(filename, modes, self->io_userdata);
    if (!handle->file)
      FREE(handle);
  }

  return handle;
}

static void* setup_fopen(const char* filename, const char* modes, void* userdata)
{
  return new_handle(userdata, filename, modes);
}

static int setup_fclose(void* file, void* userdata)
{
  const UnshieldSetup* self = userdata;
  SetupHandle* handle = file;
  int result = self->io_callbacks->fclose(handle->file, self->io_userdata);

  free(handle);
  return result;
}

static int setup_fseek(void* file, long int offset, int whence, void* userdata)
{
  const UnshieldSetup* self = userdata;
  SetupHandle* handle = file;
  uint64_t base;

  if (!handle->embedded)
    return self->io_callbacks->fseek(handle->file, offset, whence, self->io_userdata);

  base = whence == SEEK_SET ? 0 : whence == SEEK_CUR ? handle->position : handle->size;

  /* All these values are at most LONG_MAX, see read_list() */
  if (offset < 0 ? (uint64_t)-(offset + 1) + 1 > base : (uint64_t)offset > LONG_MAX - base)
    return -1;

  base = offset < 0 ? base - ((uint64_t)-(offset + 1) + 1) : base + (uint64_t)offset;
  if (!seek_to(self, handle->file, handle->offset + base))
    return -1;

  handle->position = base;
  return 0;
}

static long int setup_ftell(void* file, void* userdata)
{
  const UnshieldSetup* self = userdata;
  SetupHandle* handle = file;

  if (!handle->embedded)
    return self->io_callbacks->ftell(handle->file, self->io_userdata);

  return (long int)handle->position;
}

static size_t setup_fread(void* ptr, size_t size, size_t n, void* file, void* userdata)
{
  const UnshieldSetup* self = userdata;
  SetupHandle* handle = file;
  uint64_t available;
  size_t result;

  if (!handle->embedded)
    return self->io_callbacks->fread(ptr, size, n, handle->file, self->io_userdata);

  if (!size || handle->position >= handle->size)
    return 0;

  available = (handle->size - handle->position) / size;
  if (n > available)
    n = (size_t)available;

  result = self->io_callbacks->fread(ptr, size, n, handle->file, self->io_userdata);
  handle->position += (uint64_t)result * size;
  return result;
}

static size_t setup_fwrite(const void* ptr, size_t size, size_t n, void* file, void* userdata)
{
  const UnshieldSetup* self = userdata;
  SetupHandle* handle = file;

  if (handle->embedded)
    return 0;

  return self->io_callbacks->fwrite(ptr, size, n, handle->file, self->io_userdata);
}

static void* setup_opendir(const char* name, void* userdata)
{
  const UnshieldSetup* self = userdata;
  return self->io_callbacks->opendir(name, self->io_userdata);
}

static int setup_closedir(void* dir, void* userdata)
{
  const UnshieldSetup* self = userdata;
  return self->io_callbacks->closedir(dir, self->io_userdata);
}

static struct dirent* setup_readdir(void* dir, void* userdata)
{
  const UnshieldSetup* self = userdata;
  return self->io_callbacks->readdir(dir, self->io_userdata);
}

static const UnshieldIoCallbacks setup_io_callbacks = {
  .fopen = setup_fopen,
  .fseek = setup_fseek,
  .ftell = setup_ftell,
  .fread = setup_fread,
  .fwrite = setup_fwrite,
  .fclose = setup_fclose,
  .opendir = setup_opendir,
  .closedir = setup_closedir,
  .readdir = setup_readdir,
};

/*
   Functions for the rest of the library
 */

/**
  If the file is a single-file installer, read the cabinets in it from now on.
  Returns false if it is one but cannot be used. Any other file is left alone.
 */
bool unshield_setup_detect(Unshield* unshield, const char* filename)
{
  UnshieldSetup* self = NULL;
  void* file = NULL;
  uint64_t offset;
  uint8_t start[14];
  int count = 0;
  bool success = true;

  if (!filename || !(file = unshield_fopen(unshield, filename, "rb")))
    goto exit;

  self = NEW1(UnshieldSetup);
  if (!self || !(self->filename = strdup(filename)))
  {
    success = false;
    goto exit;
  }
  self->io_callbacks = unshield->io_callbacks;
  self->io_userdata = unshield->io_userdata;

  offset = find_end_of_program(self, file);
  if (!offset || sizeof(start) != read_at(self, file, offset, start, sizeof(start)))
    goto exit;

  if (0 == memcmp(start, "InstallShield", 14) || 0 == memcmp(start, "ISSetupStream", 14))
  {
    unshield_error("%s is an InstallShield installer with encoded files, which is not supported", filename);
    success = false;
    goto exit;
  }

  count = read_list(self, file, offset, 1, MAX_FILES);
  if (count == 0)
  {
    uint32_t max_count = READ_UINT32(start);
    count = read_list(self, file, offset + 4, 2, max_count < MAX_FILES ? max_count : MAX_FILES);
  }

  if (count != 0)
    success = count > 0 && select_set(self);

exit:
  FCLOSE(unshield, file);

  if (success && count > 0)
  {
    unshield_trace("Reading %s%s in %s", self->first->directory, self->first->name, filename);
    unshield->setup = self;
    unshield->io_callbacks = &setup_io_callbacks;
    unshield->io_userdata = self;
  }
  else
    unshield_setup_destroy(self);

  return success;
}

/** Open a volume or header of the cabinet set */
void* unshield_setup_fopen_for_reading(UnshieldSetup* self, int index, const char* suffix)
{
  const SetupFile* found = NULL;
  size_t length = get_prefix_length(self->first->name);
  SetupHandle* handle;
  char end[32];
  bool ambiguous = false;
  unsigned i;

  snprintf(end, sizeof(end), "%i.%s", index, suffix);

  for (i = 0; i < self->file_count; i++)
  {
    const SetupFile* file = &self->files[i];

    if (strlen(file->name) != length + strlen(end) ||
        !equal_text(file->name, self->first->name, length) ||
        !has_suffix(file->name, end))
      continue;

    /* The volumes can be in different directories, such as Disk1 and Disk2 */
    if (equal_text(file->directory, self->first->directory, (size_t)-1))
    {
      found = file;
      break;
    }
    if (!found)
      found = file;
    else if (!equal_text(file->directory, found->directory, (size_t)-1))
      ambiguous = true;
  }

  if (found && ambiguous && !equal_text(found->directory, self->first->directory, (size_t)-1))
  {
    unshield_error("%s contains several files with the name %s in different directories", self->filename, found->name);
    return NULL;
  }

  if (!found)
  {
    unshield_trace("There is no volume %s in %s", end, self->filename);
    return NULL;
  }

  handle = new_handle(self, self->filename, "rb");
  if (handle)
  {
    handle->embedded = true;
    handle->offset = found->offset;
    handle->size = found->size;
    if (0 != setup_fseek(handle, 0, SEEK_SET, self))
    {
      setup_fclose(handle, self);
      handle = NULL;
    }
  }

  return handle;
}

void unshield_setup_destroy(UnshieldSetup* self)
{
  unsigned i;

  if (!self)
    return;

  for (i = 0; i < self->file_count; i++)
  {
    FREE(self->files[i].name);
    FREE(self->files[i].directory);
  }
  FREE(self->files);
  FREE(self->filename);
  free(self);
}
