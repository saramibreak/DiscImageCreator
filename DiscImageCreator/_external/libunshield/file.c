#include "internal.h"
#if USE_OUR_OWN_MD5
#include "global.h"
#include "md5.h"
#else
#include <openssl/evp.h>
#endif
#include "cabfile.h"
#include "log.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#if !defined(_MSC_VER)
#include <sys/param.h>    /* for MIN(a,b) */
#endif

#ifdef _WIN32
#define fseek _fseeki64
#define ftell _ftelli64
#endif

#ifndef MIN /* missing in some platforms */
#define MIN(a,b) (((a)<(b))?(a):(b))
#endif

#include <zlib.h>

#define VERBOSE 3

#define ror8(x,n)   (((x) >> ((int)(n))) | ((x) << (8 - (int)(n))))
#define rol8(x,n)   (((x) << ((int)(n))) | ((x) >> (8 - (int)(n))))

#define BUFFER_SIZE (64*1024)

static const uint8_t END_OF_CHUNK[4] = { 0x00, 0x00, 0xff, 0xff };

/** Entries that are not used can contain anything */
static bool is_used(const FileDescriptor* fd)
{
  return !(fd->flags & UNSHIELD_FILE_INVALID) && fd->name_offset && fd->data_offset;
}

static FileDescriptor* unshield_read_file_descriptor(Unshield* unshield, int index)
{
  /* XXX: multi-volume support... */
  Header* header = unshield->header_list;
  uint8_t* p = NULL;
  uint8_t* saved_p = NULL;
  FileDescriptor* fd = NEW1(FileDescriptor);

  if (!fd)
    return NULL;

  switch (header->major_version)
  {
    case 0:
    case 5:
      saved_p = p = unshield_header_get_buffer_checked(header,
          (uint64_t)header->cab.file_table_offset +
          header->file_table[header->cab.directory_count + header->cab.source_folder_count + index],
          header->major_version == 5 ? 0x3a : 0x2a);
      if (!p)
        goto out_of_bounds;

#if VERBOSE
      unshield_trace("File descriptor offset %i: %08x", index, p - header->data);
#endif
 
      fd->volume            = header->index;

      fd->name_offset       = READ_UINT32(p); p += 4;
      fd->directory_index   = READ_UINT16(p); p += 2;
      fd->source_folder_index = READ_UINT16(p); p += 2;
      fd->flags             = READ_UINT16(p); p += 2;

      fd->expanded_size     = READ_UINT32(p); p += 4;
      fd->compressed_size   = READ_UINT32(p); p += 4;

      p += 4;
      /* 16-bit values in 32-bit fields */
      fd->dos_date          = READ_UINT16(p); p += 4;
      fd->dos_time          = READ_UINT16(p); p += 4;
      p += 8;

      fd->data_offset       = READ_UINT32(p); p += 4;
      
#if VERBOSE >= 2
      unshield_trace("Name offset:      %08x", fd->name_offset);
      unshield_trace("Directory index:  %08x", fd->directory_index);
      unshield_trace("Flags:            %04x", fd->flags);
      unshield_trace("Expanded size:    %08x", fd->expanded_size);
      unshield_trace("Compressed size:  %08x", fd->compressed_size);
      unshield_trace("DOS date:         %04x", fd->dos_date);
      unshield_trace("DOS time:         %04x", fd->dos_time);
      unshield_trace("Data offset:      %08x", fd->data_offset);
#endif

      if (header->major_version == 5)
      {
        memcpy(fd->md5, p, 0x10); p += 0x10;
        UNSHIELD_ASSERT((p - saved_p) == 0x3a);
      }

      break;

    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
    case 13:
    default:
      saved_p = p = unshield_header_get_buffer_checked(header,
          (uint64_t)header->cab.file_table_offset +
          header->cab.file_table_offset2 +
          (uint64_t)index * 0x57,
          0x57);
      if (!p)
        goto out_of_bounds;
      
#if VERBOSE
      unshield_trace("File descriptor offset: %08x", p - header->data);
#endif
      fd->flags             = READ_UINT16(p); p += 2;
      fd->expanded_size     = READ_UINT64(p); p += 8;
      fd->compressed_size   = READ_UINT64(p); p += 8;
      fd->data_offset       = READ_UINT64(p); p += 8;
      memcpy(fd->md5, p, 0x10); p += 0x10;
      p += 0x10;
      fd->name_offset       = READ_UINT32(p); p += 4;
      fd->directory_index   = READ_UINT16(p); p += 2;

      UNSHIELD_ASSERT((p - saved_p) == 0x40);

      p += 4;
      fd->dos_date = READ_UINT16(p); p += 2;
      fd->dos_time = READ_UINT16(p); p += 2;

      p += 4;
      fd->link_previous     = READ_UINT32(p); p += 4;
      fd->link_next         = READ_UINT32(p); p += 4;
      fd->link_flags        = *p; p ++;

#if VERBOSE
      if (fd->link_flags != LINK_NONE)
      {
        unshield_trace("Link: previous=%i, next=%i, flags=%i",
            fd->link_previous, fd->link_next, fd->link_flags);
      }
#endif
      
      fd->volume            = READ_UINT16(p); p += 2;

      UNSHIELD_ASSERT((p - saved_p) == 0x57);
      break;
  }

  if (!(fd->flags & UNSHIELD_FILE_COMPRESSED) &&
      fd->compressed_size != fd->expanded_size)
  {
    unshield_warning("File is not compressed but compressed size is %08x and expanded size is %08x",
        fd->compressed_size, fd->expanded_size);
  }

  if (is_used(fd) && fd->directory_index >= unshield_directory_count(unshield))
  {
    unshield_error("File %i is in directory %i, which does not exist", index, fd->directory_index);
    FREE(fd);
  }

  return fd;

out_of_bounds:
  unshield_error("Descriptor of file %i is outside the header", index);
  FREE(fd);
  return NULL;
}

static FileDescriptor* unshield_get_file_descriptor(Unshield* unshield, int index)
{
  /* XXX: multi-volume support... */
  Header* header = unshield->header_list;

  if (index < 0 || index >= (int)header->cab.file_count)
  {
    unshield_error("Invalid index");
    return NULL;
  }

  if (!header->file_descriptors)
    header->file_descriptors = calloc(header->cab.file_count, sizeof(FileDescriptor*));
  if (!header->file_descriptors)
    return NULL;

  if (!header->file_descriptors[index])
    header->file_descriptors[index] = unshield_read_file_descriptor(unshield, index);

  return header->file_descriptors[index];
}

/** Follow the links to previous files. Returns -1 if they do not end. */
static int unshield_get_first_link(Unshield* unshield, int index)
{
  int count = unshield_file_count(unshield);
  int current = index;
  int i;

  for (i = 0; i < count; i++)
  {
    FileDescriptor* fd = unshield_get_file_descriptor(unshield, current);
    if (!fd)
      return -1;

    if ((fd->flags & UNSHIELD_FILE_INVALID) || 0 == fd->data_offset)
      return -1;

    if (!(fd->link_flags & LINK_PREV))
      return current;

    current = (int)fd->link_previous;
  }

  unshield_error("The links from file %i are cyclic", index);
  return -1;
}

int unshield_file_count (Unshield* unshield)/*{{{*/
{
  if (unshield)
  {
    /* XXX: multi-volume support... */
    Header* header = unshield->header_list;

    return header->cab.file_count;
  }
  else
    return -1;
}/*}}}*/

const char* unshield_file_name (Unshield* unshield, int index)/*{{{*/
{
  FileDescriptor* fd = unshield_get_file_descriptor(unshield, index);

  if (fd)
  {
    /* XXX: multi-volume support... */
    Header* header = unshield->header_list;

    uint64_t offset = (uint64_t)header->cab.file_table_offset + fd->name_offset;

    /* Keep it: each conversion from UTF-16 uses memory until the header is closed */
    if (!fd->name && offset <= UINT32_MAX)
      fd->name = unshield_header_get_string(header, (uint32_t)offset);

    if (!fd->name)
    {
      if (!is_used(fd))
        return "";
      unshield_error("Name of file %i is outside the header", index);
    }

    return fd->name;
  }
    
  unshield_warning("Failed to get file descriptor %i", index);
  return NULL;
}/*}}}*/

static const char* get_name_for_message(Unshield* unshield, int index)
{
  const char* name = unshield_file_name(unshield, index);
  return name ? name : "damaged name";
}

bool unshield_file_is_valid(Unshield* unshield, int index)
{
  bool is_valid = false;
  FileDescriptor* fd;

  if (index < 0 || index >= unshield_file_count(unshield))
    goto exit;

  if (!(fd = unshield_get_file_descriptor(unshield, index)))
    goto exit;

  if (!is_used(fd))
    goto exit;

  if (!unshield_file_name(unshield, index))
    goto exit;

  is_valid = true;
  
exit:
  return is_valid;
}


static int unshield_uncompress (Byte *dest, uLong* destLen, Byte *source, uLong *sourceLen)/*{{{*/
{
    z_stream stream;
    int err;

    stream.next_in = source;
    stream.avail_in = (uInt)*sourceLen;

    stream.next_out = dest;
    stream.avail_out = (uInt)*destLen;

    stream.zalloc = (alloc_func)0;
    stream.zfree = (free_func)0;

    /* make second parameter negative to disable checksum verification */
    err = inflateInit2(&stream, -MAX_WBITS);
    if (err != Z_OK) return err;

    err = inflate(&stream, Z_FINISH);
    if (err != Z_STREAM_END) {
        inflateEnd(&stream);
        return err;
    }

    *destLen = stream.total_out;
    *sourceLen = stream.total_in;

    err = inflateEnd(&stream);
    return err;
}/*}}}*/

typedef struct 
{
  Unshield*         unshield;
  unsigned          index;
  FileDescriptor*   file_descriptor;
  int               volume;
  FILE*             volume_file;
  VolumeHeader      volume_header;
  unsigned          volume_bytes_left;
  unsigned          obfuscation_offset;
  bool              is_compressed; /* the flag of the file can be wrong */
  bool              is_external;    /* the file is next to the cabinet, not in a volume */
  unsigned          missing_marker_bytes; /* the file ends without this part of END_OF_CHUNK */
} UnshieldReader;

static bool unshield_reader_open_volume(UnshieldReader* reader, int volume)/*{{{*/
{
  bool success = false;
  uint64_t data_offset = 0;
  uint64_t volume_bytes_left_compressed;
  uint64_t volume_bytes_left_expanded;
  CommonHeader common_header;

  if (reader->is_external)
  {
    unshield_error("File %u (%s) next to the cabinet ends too early",
        reader->index, get_name_for_message(reader->unshield, reader->index));
    return false;
  }

next_volume:
#if VERBOSE >= 2
  unshield_trace("Open volume %i", volume);
#endif

  FCLOSE(reader->unshield, reader->volume_file);

  reader->volume_file = unshield_fopen_for_reading(reader->unshield, volume, CABINET_SUFFIX);
  if (!reader->volume_file)
  {
    unshield_error("Failed to open input cabinet file %i", volume);
    goto exit;
  }

  {
    uint8_t tmp[COMMON_HEADER_SIZE];
    uint8_t* p = tmp;

    if (COMMON_HEADER_SIZE != unshield_fread(reader->unshield, &tmp, 1, COMMON_HEADER_SIZE, reader->volume_file))
      goto exit;

    if (!unshield_read_common_header(&p, &common_header))
      goto exit;
  }
 
  memset(&reader->volume_header, 0, sizeof(VolumeHeader));

  switch (reader->unshield->header_list->major_version)
  {
    case 0:
    case 5:
      {
        uint8_t five_header[VOLUME_HEADER_SIZE_V5];
        uint8_t* p = five_header;

        if (VOLUME_HEADER_SIZE_V5 !=
            unshield_fread(reader->unshield, &five_header, 1, VOLUME_HEADER_SIZE_V5, reader->volume_file))
          goto exit;

        reader->volume_header.data_offset                = READ_UINT32(p); p += 4;
#if VERBOSE
        if (READ_UINT32(p))
          unshield_trace("Unknown = %08x", READ_UINT32(p));
#endif
        /* unknown */                                                      p += 4;
        reader->volume_header.first_file_index           = READ_UINT32(p); p += 4;
        reader->volume_header.last_file_index            = READ_UINT32(p); p += 4;
        reader->volume_header.first_file_offset          = READ_UINT32(p); p += 4;
        reader->volume_header.first_file_size_expanded   = READ_UINT32(p); p += 4;
        reader->volume_header.first_file_size_compressed = READ_UINT32(p); p += 4;
        reader->volume_header.last_file_offset           = READ_UINT32(p); p += 4;
        reader->volume_header.last_file_size_expanded    = READ_UINT32(p); p += 4;
        reader->volume_header.last_file_size_compressed  = READ_UINT32(p); p += 4;

        if (reader->volume_header.last_file_offset == 0)
          reader->volume_header.last_file_offset = INT32_MAX;
      }
      break;

    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
    case 13:
    default:
      {
        uint8_t six_header[VOLUME_HEADER_SIZE_V6];
        uint8_t* p = six_header;

        if (VOLUME_HEADER_SIZE_V6 !=
            unshield_fread(reader->unshield, &six_header, 1, VOLUME_HEADER_SIZE_V6, reader->volume_file))
          goto exit;

        reader->volume_header.data_offset                       = READ_UINT32(p); p += 4;
        reader->volume_header.data_offset_high                  = READ_UINT32(p); p += 4;
        reader->volume_header.first_file_index                  = READ_UINT32(p); p += 4;
        reader->volume_header.last_file_index                   = READ_UINT32(p); p += 4;
        reader->volume_header.first_file_offset                 = READ_UINT32(p); p += 4;
        reader->volume_header.first_file_offset_high            = READ_UINT32(p); p += 4;
        reader->volume_header.first_file_size_expanded          = READ_UINT32(p); p += 4;
        reader->volume_header.first_file_size_expanded_high     = READ_UINT32(p); p += 4;
        reader->volume_header.first_file_size_compressed        = READ_UINT32(p); p += 4;
        reader->volume_header.first_file_size_compressed_high   = READ_UINT32(p); p += 4;
        reader->volume_header.last_file_offset                  = READ_UINT32(p); p += 4;
        reader->volume_header.last_file_offset_high             = READ_UINT32(p); p += 4;
        reader->volume_header.last_file_size_expanded           = READ_UINT32(p); p += 4;
        reader->volume_header.last_file_size_expanded_high      = READ_UINT32(p); p += 4;
        reader->volume_header.last_file_size_compressed         = READ_UINT32(p); p += 4;
        reader->volume_header.last_file_size_compressed_high    = READ_UINT32(p); p += 4;
      }
      break;
  }
  
#if VERBOSE >= 2
  unshield_trace("First file index = %i, last file index = %i",
      reader->volume_header.first_file_index, reader->volume_header.last_file_index);
  unshield_trace("First file offset = %08x, last file offset = %08x",
      reader->volume_header.first_file_offset, reader->volume_header.last_file_offset);
#endif

  /* IS5 descriptors can name a volume preceding the file's first segment. */
  if (reader->volume == 0 && reader->unshield->header_list->major_version <= 5 &&
      reader->index > reader->volume_header.last_file_index)
  {
    volume++;
    goto next_volume;
  }

  /* enable support for split archives for IS5 */
  if (reader->unshield->header_list->major_version == 5)
  {
    if (reader->index < (reader->unshield->header_list->cab.file_count - 1) &&
        reader->index == reader->volume_header.last_file_index && 
        reader->volume_header.last_file_size_compressed != reader->file_descriptor->compressed_size)
    {
      unshield_trace("IS5 split file last in volume");
      reader->file_descriptor->flags |= UNSHIELD_FILE_SPLIT;
    }
    else if (reader->index > 0 &&
        reader->index == reader->volume_header.first_file_index && 
        reader->volume_header.first_file_size_compressed != reader->file_descriptor->compressed_size)
    {
      unshield_trace("IS5 split file first in volume");
      reader->file_descriptor->flags |= UNSHIELD_FILE_SPLIT;
    }
  }

  if (reader->file_descriptor->flags & UNSHIELD_FILE_SPLIT)
  {   
#if VERBOSE
    unshield_trace(/*"Total bytes left = 0x08%x, "*/"previous data offset = 0x08%x",
        /*total_bytes_left, */data_offset); 
#endif

    if (reader->index == reader->volume_header.last_file_index && reader->volume_header.last_file_offset != 0x7FFFFFFF)
    {
      /* can be first file too... */
#if VERBOSE
      unshield_trace("Index %i is last file in cabinet file %i",
          reader->index, volume);
#endif

      data_offset                   = reader->volume_header.last_file_offset;
      volume_bytes_left_expanded    = reader->volume_header.last_file_size_expanded;
      volume_bytes_left_compressed  = reader->volume_header.last_file_size_compressed;
    }
    else if (reader->index == reader->volume_header.first_file_index)
    {
#if VERBOSE
      unshield_trace("Index %i is first file in cabinet file %i",
          reader->index, volume);
#endif

      data_offset                   = reader->volume_header.first_file_offset;
      volume_bytes_left_expanded    = reader->volume_header.first_file_size_expanded;
      volume_bytes_left_compressed  = reader->volume_header.first_file_size_compressed;
    }
    else
    {
      unshield_error("Split file %i has no segment in volume %i", reader->index, volume);
      goto exit;
    }

#if VERBOSE
    unshield_trace("Will read 0x%08x bytes from offset 0x%08x",
        volume_bytes_left_compressed, data_offset);
#endif
  }
  else
  {
    data_offset                  = reader->file_descriptor->data_offset;
    volume_bytes_left_expanded   = reader->file_descriptor->expanded_size;
    volume_bytes_left_compressed = reader->file_descriptor->compressed_size;
  }

  /* For a split file, the expanded size is that of the whole file, also if it is
     not compressed. The compressed size is that of the part in this volume. */
  if (reader->file_descriptor->flags & (UNSHIELD_FILE_COMPRESSED | UNSHIELD_FILE_SPLIT))
    reader->volume_bytes_left = volume_bytes_left_compressed;
  else
    reader->volume_bytes_left = volume_bytes_left_expanded;

  if (0 != unshield_fseek(reader->unshield, reader->volume_file, data_offset, SEEK_SET))
  {
    unshield_error("Failed to find the data of file %i in volume %i", reader->index, volume);
    goto exit;
  }

  reader->volume = volume;
  success = true;

exit:
  return success;
}/*}}}*/

void unshield_deobfuscate(unsigned char* buffer, size_t size, unsigned* seed)
{
  unsigned tmp_seed = *seed;
  
  for (; size > 0; size--, buffer++, tmp_seed++)
  {
    *buffer = ror8(*buffer ^ 0xd5, 2) - (tmp_seed % 0x47);
  }

  *seed = tmp_seed;
}

static void unshield_reader_deobfuscate(UnshieldReader* reader, uint8_t* buffer, size_t size)
{
  unshield_deobfuscate(buffer, size, &reader->obfuscation_offset);
}

static bool unshield_reader_read(UnshieldReader* reader, void* buffer, size_t size)/*{{{*/
{
  bool success = false;
  uint8_t* p = buffer;
  size_t bytes_left = size;

#if VERBOSE >= 3
    unshield_trace("unshield_reader_read start: bytes_left = 0x%x, volume_bytes_left = 0x%x", 
        bytes_left, reader->volume_bytes_left);
#endif

  for (;;)
  {
    /* 
       Read as much as possible from this volume
     */
    size_t bytes_to_read = MIN(bytes_left, reader->volume_bytes_left);

#if VERBOSE >= 3
    unshield_trace("Trying to read 0x%x bytes from offset %08x in volume %i", 
        bytes_to_read, unshield_ftell(reader->unshield, reader->volume_file), reader->volume);
#endif
    if (bytes_to_read == 0)
    {
      if ((reader->file_descriptor->flags & UNSHIELD_FILE_SPLIT) && reader->volume_bytes_left == 0)
      {
        if (!unshield_reader_open_volume(reader, reader->volume + 1))
        {
          unshield_error("bytes_to_read is zero and failed to open next volume %i",
              reader->volume + 1);
          goto exit;
        }
        continue;
      }
      unshield_error("bytes_to_read can't be zero");
      goto exit;
    }

    if (bytes_to_read != unshield_fread(reader->unshield, p, 1, bytes_to_read, reader->volume_file))
    {
      unshield_error("Failed to read 0x%08x bytes of file %i (%s) from volume %i. Current offset = 0x%08x",
          bytes_to_read, reader->index, 
          get_name_for_message(reader->unshield, reader->index), reader->volume,
          unshield_ftell(reader->unshield, reader->volume_file));
      goto exit;
    }

    bytes_left -= bytes_to_read;
    reader->volume_bytes_left -= bytes_to_read;

#if VERBOSE >= 3
    unshield_trace("bytes_left = %i, volume_bytes_left = %i", 
        bytes_left, reader->volume_bytes_left);
#endif

    if (!bytes_left)
      break;

    p += bytes_to_read;

    /*
       Open next volume
     */

    if (!unshield_reader_open_volume(reader, reader->volume + 1))
    {
      unshield_error("Failed to open volume %i to read %i more bytes",
          reader->volume + 1, bytes_to_read);
      goto exit;
    }
  }

  /* IS5 cabinets can have this flag set although the data is not obfuscated */
  if (reader->unshield->header_list->major_version > 5 &&
      (reader->file_descriptor->flags & UNSHIELD_FILE_OBFUSCATED))
    unshield_reader_deobfuscate(reader, buffer, size);

  success = true;

exit:
  return success;
}/*}}}*/

static void unshield_reader_destroy(UnshieldReader* reader);

/* The last data can be written when the file is closed, so that can fail too. */
static bool close_output(Unshield* unshield, FILE** output, const char* filename)
{
  int result = *output ? unshield_fclose(unshield, *output) : 0;

  *output = NULL;
  if (result != 0)
    unshield_error("Failed to write to file '%s' when closing it", filename);
  return result == 0;
}

/* Does the cabinet say that its files are next to it? */
static bool has_external_files(const Unshield* unshield)
{
  return unshield->header_list->major_version <= 5 &&
      (unshield->header_list->common.volume_info & VOLUME_INFO_EXTERNAL_FILES) != 0;
}

static bool is_empty(const FileDescriptor* fd)
{
  return fd->expanded_size == 0 && fd->compressed_size == 0;
}

/* The folder on the disc where the file is, or NULL if the cabinet has no such folders */
static const char* unshield_source_folder(Unshield* unshield, int index)
{
  Header* header = unshield->header_list;
  const FileDescriptor* fd = unshield_get_file_descriptor(unshield, index);
  uint64_t offset;

  if (!fd || fd->source_folder_index >= header->cab.source_folder_count)
    return NULL;

  offset = (uint64_t)header->cab.file_table_offset +
           header->file_table[header->cab.directory_count + fd->source_folder_index];

  return offset <= 0xffffffffu ? unshield_header_get_string(header, (uint32_t)offset) : NULL;
}

/*
 * Files next to the cabinet are in the folder of their file group, if it has one.
 */
static FILE* unshield_open_external(Unshield* unshield, int index, const char* directory, const char* name)/*{{{*/
{
    const char* source_folder = unshield_source_folder(unshield, index);
    int i;

    if (source_folder)
    {
        FILE* file = unshield_fopen_on_disc(unshield, source_folder, name);
        if (file)
            return file;
    }

    for (i = 0; i < unshield_file_group_count(unshield); i++)
    {
        const UnshieldFileGroup* group = unshield_file_group_get(unshield, i);
        const char* folder = unshield_file_group_folder(group);

        if (folder && *folder && group->first_file <= index && index <= group->last_file)
        {
            FILE* file = unshield_fopen_next_to_cabinet(unshield, folder, directory, name);
            if (file)
                return file;
        }
    }

    return unshield_fopen_next_to_cabinet(unshield, NULL, directory, name);
}/*}}}*/

/*
 * Is a file next to the cabinet really compressed, if its sizes do not tell?
 * Then the data ends with END_OF_CHUNK and has the right size when it is
 * decompressed. Other files can have the same end.
 */
static bool can_be_inflated(Unshield* unshield, FILE* file, const FileDescriptor* fd)/*{{{*/
{
    uint8_t tail[sizeof(END_OF_CHUNK)];
    uint64_t bytes_left = fd->compressed_size;
    uint64_t total = 0;
    Bytef* buffer = NULL;
    z_stream stream;
    bool is_end_reached = false;
    bool result = false;

    if (bytes_left < sizeof(tail) || bytes_left > LONG_MAX ||
        unshield_fseek(unshield, file, (long)(bytes_left - sizeof(tail)), SEEK_SET) != 0 ||
        sizeof(tail) != unshield_fread(unshield, tail, 1, sizeof(tail), file) ||
        memcmp(tail, END_OF_CHUNK, sizeof(tail)) != 0 ||
        unshield_fseek(unshield, file, 0, SEEK_SET) != 0)
        goto exit;

    memset(&stream, 0, sizeof(stream));
    buffer = malloc(2 * BUFFER_SIZE);
    if (!buffer || inflateInit2(&stream, -MAX_WBITS) != Z_OK)
        goto exit;

    while (!is_end_reached && total <= fd->expanded_size)
    {
        int status;

        if (stream.avail_in == 0 && bytes_left > 0)
        {
            size_t size = MIN(bytes_left, BUFFER_SIZE);
            if (size != unshield_fread(unshield, buffer, 1, size, file))
                break;
            bytes_left -= size;
            stream.next_in = buffer;
            stream.avail_in = (uInt)size;
        }

        stream.next_out = buffer + BUFFER_SIZE;
        stream.avail_out = BUFFER_SIZE;
        status = inflate(&stream, Z_SYNC_FLUSH);
        if (status != Z_OK && status != Z_STREAM_END && status != Z_BUF_ERROR)
            break;

        total += BUFFER_SIZE - stream.avail_out;
        is_end_reached = status == Z_STREAM_END ||
            (stream.avail_in == 0 && bytes_left == 0 && stream.avail_out > 0);
    }

    inflateEnd(&stream);
    result = is_end_reached && total == fd->expanded_size;

exit:
    free(buffer);
    unshield_fseek(unshield, file, 0, SEEK_SET);
    return result;
}/*}}}*/

static UnshieldReader* unshield_reader_create_external(/*{{{*/
        Unshield* unshield,
        int index,
        FileDescriptor* file_descriptor)
{
    bool success = false;
    const char* file_name = unshield_file_name(unshield, index);
    const char* directory_name = unshield_directory_name(unshield, file_descriptor->directory_index);
    long long file_size;
    long long missing;

    UnshieldReader* reader = NEW1(UnshieldReader);
    if (!reader)
        goto exit;

    reader->unshield          = unshield;
    reader->index             = index;
    reader->file_descriptor   = file_descriptor;

    if (!directory_name || !file_name)
    {
        unshield_error("Failed to get the path of file %i", index);
        goto exit;
    }

    reader->volume_file = unshield_open_external(unshield, index, directory_name, file_name);
    if (!reader->volume_file)
    {
        if (has_external_files(unshield) || unshield->header_list->cab.source_folder_count > 0)
            unshield_error("The files of this cabinet are next to it, but file %i (%s) was not found there",
                index, get_name_for_message(unshield, index));
        else
            unshield_error("The cabinet ends before file %i (%s), so it is probably cut off. "
                "The file was not found next to it either",
                index, get_name_for_message(unshield, index));
        goto exit;
    }

    file_size = unshield_fsize(unshield, reader->volume_file);
    if (file_size < -1)
        file_size += 1LL << 32; /* a file of 2 GB or more, where long has 32 bits */
    missing = (long long)file_descriptor->compressed_size - file_size;

    /* Files are often stored as they are, also when they are marked as compressed.
       Then both sizes are the same. A small file can also have the same size
       when it really is compressed, but then it can be decompressed, or only
       a part of the end of chunk marker is missing. */
    reader->is_external = true;
    reader->is_compressed = (file_descriptor->flags & UNSHIELD_FILE_COMPRESSED) &&
        (file_descriptor->compressed_size != file_descriptor->expanded_size ||
         (missing > 0 && missing <= (long long)sizeof(END_OF_CHUNK)) ||
         can_be_inflated(unshield, reader->volume_file, file_descriptor));

    /* There can be more data after a compressed file. If it is larger than the
       expanded file, it can also be cut off at the size of the expanded file. */
    if (file_size != (long long)file_descriptor->expanded_size &&
        (!reader->is_compressed || missing > (long long)sizeof(END_OF_CHUNK)))
    {
        unshield_error("File %i (%s) next to the cabinet has %lld bytes, but should have %lld",
            index, get_name_for_message(unshield, index), file_size,
            (long long)(reader->is_compressed ? file_descriptor->compressed_size : file_descriptor->expanded_size));
        goto exit;
    }

    if (!reader->is_compressed) {
        reader->volume_bytes_left = file_descriptor->expanded_size;
    }
    else if (missing > 0) {
        /* Normally the compressed data ends with an end of chunk marker, but it
           can miss a part of it. This seems to happen for small files, where
           both sizes are almost the same. */
        reader->volume_bytes_left = (unsigned)file_size;
        reader->missing_marker_bytes = (unsigned)MIN((long long)sizeof(END_OF_CHUNK), missing);
    }
    else {
        reader->volume_bytes_left = file_descriptor->compressed_size;
    }

    success = true;

exit:
    if (success)
        return reader;

    unshield_reader_destroy(reader);
    return NULL;
}

static UnshieldReader* unshield_reader_create(/*{{{*/
    Unshield* unshield, 
    int index,
    FileDescriptor* file_descriptor)
{
  bool success = false;
  
  UnshieldReader* reader = NEW1(UnshieldReader);
  if (!reader)
    return NULL;

  reader->unshield          = unshield;
  reader->index             = index;
  reader->file_descriptor   = file_descriptor;
  reader->is_compressed     = (file_descriptor->flags & UNSHIELD_FILE_COMPRESSED) != 0;

  if (!unshield_reader_open_volume(reader, file_descriptor->volume))
  {
    unshield_error("Failed to open volume %i", file_descriptor->volume);
    goto exit;
  }

  success = true;

exit:
  if (success)
    return reader;

  FCLOSE(reader->unshield, reader->volume_file);
  FREE(reader);
  return NULL;
}/*}}}*/

static void unshield_reader_destroy(UnshieldReader* reader)/*{{{*/
{
  if (reader)
  {
    FCLOSE(reader->unshield, reader->volume_file);
    free(reader);
  }
}/*}}}*/


/** A file starts where the volume ends, or after that. An empty file may do so. */
static bool is_after_volume(UnshieldReader* reader)
{
  const FileDescriptor* fd = reader->file_descriptor;
  long long volume_size;

  if (is_empty(fd))
    return false;

  volume_size = unshield_fsize(reader->unshield, reader->volume_file);

  /* The offset of a split file can be for another volume. */
  if (fd->flags & UNSHIELD_FILE_SPLIT)
    return volume_size == (long long)fd->data_offset;

  return volume_size >= 0 && (uint64_t)volume_size <= fd->data_offset;
}

/*
 * If filename is NULL, just throw away the result
 */
bool unshield_file_save (Unshield* unshield, int index, const char* filename)/*{{{*/
{
  bool success = false;
  FILE* output = NULL;
  unsigned char* input_buffer   = (unsigned char*)malloc(BUFFER_SIZE+1);
  unsigned char* output_buffer  = (unsigned char*)malloc(BUFFER_SIZE);
  unsigned int bytes_left;
  uLong total_written = 0;
  UnshieldReader* reader = NULL;
  FileDescriptor* file_descriptor;

#if USE_OUR_OWN_MD5
  MD5_CTX md5;
  MD5Init(&md5);
#else
  EVP_MD_CTX *md5 = EVP_MD_CTX_new();
  EVP_MD_CTX_init(md5);
  EVP_DigestInit_ex(md5, EVP_md5(), NULL);
#endif

  if (!unshield)
    goto exit;

  if (!(file_descriptor = unshield_get_file_descriptor(unshield, index)))
  {
    unshield_error("Failed to get file descriptor for file %i", index);
    goto exit;
  }

  if ((file_descriptor->flags & UNSHIELD_FILE_INVALID) || 0 == file_descriptor->data_offset)
  {
    /* invalid file */
    goto exit;
  }

  if (file_descriptor->link_flags & LINK_PREV)
  {
    int first = unshield_get_first_link(unshield, index);
    if (first >= 0)
      success = unshield_file_save(unshield, first, filename);
    goto exit;
  }

  if (has_external_files(unshield) && !is_empty(file_descriptor))
  {
    success = unshield_file_save_old(unshield, index, filename);
    goto exit;
  }

  reader = unshield_reader_create(unshield, index, file_descriptor);
  if (!reader)
  {
    unshield_error("Failed to create data reader for file %i", index);
    goto exit;
  }

  if (is_after_volume(reader))
  {
    /* This also reads files next to the cabinet, which do not depend on its compression. */
    if (unshield->header_list->major_version <= 5 && !unshield->setup)
    {
      success = unshield_file_save_old(unshield, index, filename);
      goto exit;
    }
    unshield_error("File %i is not inside the cabinet.", index);
    goto exit;
  }

  if (filename) 
  {
    output = unshield_fopen(unshield, filename, "wb");
    if (!output)
    {
      unshield_error("Failed to open output file '%s'", filename);
      goto exit;
    }
  }

  if (file_descriptor->flags & UNSHIELD_FILE_COMPRESSED)
    bytes_left = file_descriptor->compressed_size;
  else
    bytes_left = file_descriptor->expanded_size;

  /*unshield_trace("Bytes to read: %i", bytes_left);*/

  while (bytes_left > 0)
  {
    uLong bytes_to_write = BUFFER_SIZE;
    int result;

    if (file_descriptor->flags & UNSHIELD_FILE_COMPRESSED)
    {
      uLong read_bytes;
      uint16_t bytes_to_read = 0;
      uint8_t bytes_to_read_bytes[2];

      if (!unshield_reader_read(reader, bytes_to_read_bytes, sizeof(bytes_to_read_bytes)))
      {
        unshield_error("Failed to read %i bytes of file %i (%s) from input cabinet file %i",
            sizeof(bytes_to_read_bytes), index, get_name_for_message(unshield, index), file_descriptor->volume);
        goto exit;
      }

      bytes_to_read = READ_UINT16(bytes_to_read_bytes);
      if (bytes_to_read == 0)
      {
        unshield_error("bytes_to_read can't be zero");
        unshield_error("HINT: Try unshield_file_save_old() or -O command line parameter!");
        goto exit;
      }

      if (!unshield_reader_read(reader, input_buffer, bytes_to_read))
      {
#if VERBOSE
        unshield_error("Failed to read %i bytes of file %i (%s) from input cabinet file %i", 
            bytes_to_read, index, get_name_for_message(unshield, index), file_descriptor->volume);
#endif
        goto exit;
      }

      /* add a null byte to make inflate happy */
      input_buffer[bytes_to_read] = 0;
      read_bytes = bytes_to_read+1;
      result = unshield_uncompress(output_buffer, &bytes_to_write, input_buffer, &read_bytes);

      if (Z_OK != result)
      {
        unshield_error("Decompression failed with code %i. bytes_to_read=%i, volume_bytes_left=%i, volume=%i, read_bytes=%i", 
            result, bytes_to_read, reader->volume_bytes_left, file_descriptor->volume, read_bytes);
        if (result == Z_DATA_ERROR)
        {
          unshield_error("HINT: Try unshield_file_save_old() or -O command line parameter!");
        }
        goto exit;
      }

#if VERBOSE >= 3
    unshield_trace("read_bytes = %i", 
        read_bytes);
#endif

      bytes_left -= 2;
      bytes_left -= bytes_to_read;
    }
    else
    {
      bytes_to_write = MIN(bytes_left, BUFFER_SIZE);

      if (!unshield_reader_read(reader, output_buffer, bytes_to_write))
      {
#if VERBOSE
        unshield_error("Failed to read %i bytes from input cabinet file %i", 
            bytes_to_write, file_descriptor->volume);
#endif
        goto exit;
      }

      bytes_left -= bytes_to_write;
    }

#if USE_OUR_OWN_MD5
    MD5Update(&md5, output_buffer, bytes_to_write);
#else
    EVP_DigestUpdate(md5, output_buffer, bytes_to_write);
#endif

    if (output)
    {
      if (bytes_to_write != unshield_fwrite(unshield, output_buffer, 1, bytes_to_write, output))
      {
        unshield_error("Failed to write %i bytes to file '%s'", bytes_to_write, filename);
        goto exit;
      }
    }

    total_written += bytes_to_write;
  }

  if (file_descriptor->expanded_size != total_written)
  {
    unshield_error("Expanded size expected to be %i, but was %i", 
        file_descriptor->expanded_size, total_written);
    goto exit;
  }

  if (unshield_has_checksums(unshield))
  {
    unsigned char md5result[16];
#if USE_OUR_OWN_MD5
    MD5Final(md5result, &md5);
#else
    EVP_DigestFinal_ex(md5, md5result, NULL);
#endif

    if (0 != memcmp(md5result, file_descriptor->md5, 16))
    {
      unshield_error("MD5 checksum failure for file %i (%s)", 
          index, get_name_for_message(unshield, index));
      goto exit;
    }
  }

  success = close_output(unshield, &output, filename);
  
exit:
#if !USE_OUR_OWN_MD5
  EVP_MD_CTX_free(md5);
  md5 = NULL;
#endif
  unshield_reader_destroy(reader);
  FCLOSE(unshield, output);
  FREE(input_buffer);
  FREE(output_buffer);
  return success;
}/*}}}*/

int unshield_file_directory(Unshield* unshield, int index)/*{{{*/
{
  FileDescriptor* fd = unshield_get_file_descriptor(unshield, index);
  if (fd)
  {
    return fd->directory_index;
  }
  else
    return -1;
}/*}}}*/

size_t unshield_file_size(Unshield* unshield, int index)/*{{{*/
{
  FileDescriptor* fd = unshield_get_file_descriptor(unshield, index);
  if (fd)
  {
    return fd->expanded_size;
  }
  else
    return 0;
}/*}}}*/

bool unshield_file_date (Unshield* unshield, int index, struct tm* date)/*{{{*/
{
  FileDescriptor* fd = unshield_get_file_descriptor(unshield, index);

  return fd && unshield_dos_to_tm(fd->dos_date, fd->dos_time, date);
}/*}}}*/

uint64_t unshield_file_size_compressed(Unshield* unshield, int index)/*{{{*/
{
  FileDescriptor* fd = unshield_get_file_descriptor(unshield, index);
  if (fd) {
    return fd->compressed_size;
  } else
    return 0;
}/*}}}*/

uint16_t unshield_file_flags_raw(Unshield* unshield, int index)/*{{{*/
{
  FileDescriptor* fd = unshield_get_file_descriptor(unshield, index);
  if (fd) {
    return fd->flags;
  } else
    return 0;
}/*}}}*/

bool unshield_file_save_raw(Unshield* unshield, int index, const char* filename)
{
  /* XXX: Thou Shalt Not Cut & Paste... */
  bool success = false;
  FILE* output = NULL;
  unsigned char* input_buffer   = (unsigned char*)malloc(BUFFER_SIZE);
  unsigned char* output_buffer  = (unsigned char*)malloc(BUFFER_SIZE);
  unsigned int bytes_left;
  UnshieldReader* reader = NULL;
  FileDescriptor* file_descriptor;

  if (!unshield)
    goto exit;

  if (!(file_descriptor = unshield_get_file_descriptor(unshield, index)))
  {
    unshield_error("Failed to get file descriptor for file %i", index);
    goto exit;
  }

  if ((file_descriptor->flags & UNSHIELD_FILE_INVALID) || 0 == file_descriptor->data_offset)
  {
    /* invalid file */
    goto exit;
  }

  if (file_descriptor->link_flags & LINK_PREV)
  {
    int first = unshield_get_first_link(unshield, index);
    if (first >= 0)
      success = unshield_file_save_raw(unshield, first, filename);
    goto exit;
  }

  reader = unshield_reader_create(unshield, index, file_descriptor);
  if (!reader)
  {
    unshield_error("Failed to create data reader for file %i", index);
    goto exit;
  }

  if ((has_external_files(unshield) && !is_empty(file_descriptor)) || is_after_volume(reader))
  {
    unshield_error("File %i is not inside the cabinet.", index);
    goto exit;
  }

  if (filename) 
  {
    output = unshield_fopen(unshield, filename, "wb");
    if (!output)
    {
      unshield_error("Failed to open output file '%s'", filename);
      goto exit;
    }
  }

  if (file_descriptor->flags & UNSHIELD_FILE_COMPRESSED)
    bytes_left = file_descriptor->compressed_size;
  else
    bytes_left = file_descriptor->expanded_size;

  /*unshield_trace("Bytes to read: %i", bytes_left);*/

  while (bytes_left > 0)
  {
    uLong bytes_to_write = MIN(bytes_left, BUFFER_SIZE);

    if (!unshield_reader_read(reader, output_buffer, bytes_to_write))
    {
#if VERBOSE
      unshield_error("Failed to read %i bytes from input cabinet file %i", 
          bytes_to_write, file_descriptor->volume);
#endif
      goto exit;
    }

    bytes_left -= bytes_to_write;

      if (output) {
          if (bytes_to_write != unshield_fwrite(unshield, output_buffer, 1, bytes_to_write, output)) {
              unshield_error("Failed to write %i bytes to file '%s'", bytes_to_write, filename);
              goto exit;
          }
      }
  }

  success = close_output(unshield, &output, filename);
  
exit:
  unshield_reader_destroy(reader);
  FCLOSE(unshield, output);
  FREE(input_buffer);
  FREE(output_buffer);
  return success;
}

/*
 * Look at how the data of one file is divided into chunks.
 *
 * New compression: each chunk is preceded by its size in two bytes, so
 * following the sizes ends exactly at the end of the data.
 * Old compression: there are no sizes, but each chunk, and thus the data, ends
 * with END_OF_CHUNK.
 */
typedef enum
{
  CHUNKS_UNKNOWN,
  CHUNKS_NEW,
  CHUNKS_OLD
} ChunkFormat;

static ChunkFormat unshield_detect_chunk_format(Unshield* unshield, FILE* file, long offset, long size)/*{{{*/
{
  uint8_t tail[sizeof(END_OF_CHUNK)];
  long position = 0;
  bool is_new;
  bool is_old;

  while (position < size)
  {
    uint8_t p[2];
    uint16_t chunk_size;

    if (unshield_fseek(unshield, file, offset + position, SEEK_SET) != 0 ||
        sizeof(p) != unshield_fread(unshield, p, 1, sizeof(p), file))
      return CHUNKS_UNKNOWN;

    chunk_size = READ_UINT16(p);
    if (chunk_size == 0)
      break;

    position += (long)sizeof(p) + chunk_size;
  }

  is_new = position == size;

  if (size < (long)sizeof(tail) ||
      unshield_fseek(unshield, file, offset + size - (long)sizeof(tail), SEEK_SET) != 0 ||
      sizeof(tail) != unshield_fread(unshield, tail, 1, sizeof(tail), file))
    return is_new ? CHUNKS_NEW : CHUNKS_UNKNOWN;

  is_old = memcmp(tail, END_OF_CHUNK, sizeof(tail)) == 0;

  if (is_new == is_old)
    return CHUNKS_UNKNOWN;

  return is_old ? CHUNKS_OLD : CHUNKS_NEW;
}/*}}}*/

bool unshield_is_old_compression(Unshield* unshield)/*{{{*/
{
  int i;
  int count;
  bool external = false;

  if (!unshield || !unshield->header_list || unshield->header_list->major_version > 5)
    return false;

  /* Only unshield_file_save_old() can read files stored outside the cabinet. */
  if (has_external_files(unshield))
    return true;

  count = unshield_file_count(unshield);

  for (i = 0; i < count; i++)
  {
    ChunkFormat format = CHUNKS_UNKNOWN;
    UnshieldReader* reader;
    long long volume_size;
    FileDescriptor* fd = unshield_get_file_descriptor(unshield, i);

    if (!fd || (fd->flags & (UNSHIELD_FILE_SPLIT | UNSHIELD_FILE_INVALID)) ||
        (fd->link_flags & LINK_PREV) || !fd->data_offset || !fd->expanded_size)
      continue;

    reader = unshield_reader_create(unshield, i, fd);
    if (!reader)
      continue; /* missing volume: extraction will report it */

    volume_size = unshield_fsize(unshield, reader->volume_file);
    if (volume_size == (long long)fd->data_offset)
      external = true;
    /* Opening the volume can reveal that the file is split. */
    else if ((fd->flags & UNSHIELD_FILE_COMPRESSED) && !(fd->flags & UNSHIELD_FILE_SPLIT) &&
        fd->compressed_size && volume_size <= LONG_MAX &&
        (long long)fd->data_offset < volume_size &&
        (long long)fd->compressed_size <= volume_size - (long long)fd->data_offset)
      format = unshield_detect_chunk_format(unshield, reader->volume_file,
          (long)fd->data_offset, (long)fd->compressed_size);

    unshield_reader_destroy(reader);

    if (format != CHUNKS_UNKNOWN)
    {
      unshield_trace("File %i uses %s compression", i, format == CHUNKS_OLD ? "old" : "new");
      return format == CHUNKS_OLD;
    }
  }

  return external;
}/*}}}*/

/*
 * Old compression: the data is one deflate stream. It has an END_OF_CHUNK after
 * each chunk, but that is part of the stream, and the same bytes can also occur
 * inside a chunk. So do not search for them, just let zlib read all of it.
 */
static bool unshield_inflate_old(/*{{{*/
    UnshieldReader* reader,
    unsigned char* input_buffer,   /* BUFFER_SIZE bytes */
    unsigned char* output_buffer,  /* BUFFER_SIZE bytes */
    FILE* output,
    const char* filename,
    uLong* total_written)
{
  Unshield* unshield = reader->unshield;
  uLong bytes_left = reader->file_descriptor->expanded_size;
  bool success = false;
  z_stream stream;
  int result;

  memset(&stream, 0, sizeof(stream));
  stream.avail_out = BUFFER_SIZE;

  /* make second parameter negative to disable checksum verification */
  result = inflateInit2(&stream, -MAX_WBITS);
  if (result != Z_OK)
  {
    unshield_error("Failed to initialize decompression, code %i", result);
    return false;
  }

  while (bytes_left > 0 || stream.avail_out == 0)
  {
    size_t size;

    if (stream.avail_in == 0 && bytes_left > 0 &&
        reader->volume_bytes_left == 0 && reader->missing_marker_bytes > 0)
    {
      size = reader->missing_marker_bytes;
      memcpy(input_buffer, END_OF_CHUNK + sizeof(END_OF_CHUNK) - size, size);
      reader->missing_marker_bytes = 0;
      stream.next_in = input_buffer;
      stream.avail_in = (uInt)size;
    }
    else if (stream.avail_in == 0 && bytes_left > 0)
    {
      if (reader->volume_bytes_left == 0 && !unshield_reader_open_volume(reader, reader->volume + 1))
      {
        unshield_error("Failed to open volume %i to read %lu more bytes",
            reader->volume + 1, bytes_left);
        goto exit;
      }

      size = MIN(reader->volume_bytes_left, BUFFER_SIZE);
      if (!unshield_reader_read(reader, input_buffer, size))
      {
        unshield_error("Failed to read data of file %i (%s) from input cabinet file %i",
            reader->index, get_name_for_message(unshield, reader->index), reader->volume);
        goto exit;
      }

      stream.next_in = input_buffer;
      stream.avail_in = (uInt)size;
    }

    stream.next_out = output_buffer;
    stream.avail_out = BUFFER_SIZE;

    result = inflate(&stream, Z_SYNC_FLUSH);
    if (result != Z_OK && result != Z_STREAM_END && result != Z_BUF_ERROR)
    {
      unshield_error("Decompression of file %i (%s) failed with code %i",
          reader->index, get_name_for_message(unshield, reader->index), result);
      goto exit;
    }

    size = BUFFER_SIZE - stream.avail_out;
    if (size > bytes_left)
    {
      unshield_error("File %i (%s) is larger than the expected %u bytes", reader->index,
          get_name_for_message(unshield, reader->index), (unsigned)reader->file_descriptor->expanded_size);
      goto exit;
    }

    if (output && size != unshield_fwrite(unshield, output_buffer, 1, size, output))
    {
      unshield_error("Failed to write %lu bytes to file '%s'", (unsigned long)size, filename);
      goto exit;
    }

    bytes_left -= size;
    *total_written += size;

    if (result == Z_STREAM_END)
      break;
  }

  success = true;

exit:
  inflateEnd(&stream);
  return success;
}/*}}}*/

bool unshield_file_save_old(Unshield* unshield, int index, const char* filename)/*{{{*/
{
  /* XXX: Thou Shalt Not Cut & Paste... */
  bool success = false;
  FILE* output = NULL;
  unsigned char* input_buffer   = (unsigned char*)malloc(BUFFER_SIZE);
  unsigned char* output_buffer  = (unsigned char*)malloc(BUFFER_SIZE);
  unsigned int bytes_left;
  uLong total_written = 0;
  UnshieldReader* reader = NULL;
  bool is_external;
  FileDescriptor* file_descriptor;

  if (!unshield)
    goto exit;

  if (!(file_descriptor = unshield_get_file_descriptor(unshield, index)))
  {
    unshield_error("Failed to get file descriptor for file %i", index);
    goto exit;
  }

  if ((file_descriptor->flags & UNSHIELD_FILE_INVALID) || 0 == file_descriptor->data_offset)
  {
    /* invalid file */
    goto exit;
  }

  if (file_descriptor->link_flags & LINK_PREV)
  {
    int first = unshield_get_first_link(unshield, index);
    if (first >= 0)
      success = unshield_file_save_old(unshield, first, filename);
    goto exit;
  }

  is_external = has_external_files(unshield) && !is_empty(file_descriptor);
  if (!is_external)
  {
    reader = unshield_reader_create(unshield, index, file_descriptor);
    if (!reader)
    {
      unshield_error("Failed to create data reader for file %i", index);
      goto exit;
    }

    is_external = is_after_volume(reader);
  }

  if (is_external)
  {
      if (unshield->setup)
      {
        unshield_error("File %i (%s) is stored outside the cabinet, which is not supported inside an installer",
            index, get_name_for_message(unshield, index));
        goto exit;
      }
      unshield_trace("File %i is not inside the cabinet. Trying external file!", index);
      unshield_reader_destroy(reader);
      reader = unshield_reader_create_external(unshield, index, file_descriptor);
      if (!reader)
      {
          goto exit;
      }
  }

  if (filename) 
  {
    output = unshield_fopen(unshield, filename, "wb");
    if (!output)
    {
      unshield_error("Failed to open output file '%s'", filename);
      goto exit;
    }
  }

  bytes_left = file_descriptor->expanded_size;

#if VERBOSE >= 4
  unshield_trace("Bytes to write: %i", bytes_left);
#endif

  if (reader->is_compressed)
  {
    if (!unshield_inflate_old(reader, input_buffer, output_buffer, output, filename, &total_written))
      goto exit;
    bytes_left = 0;
  }

  while (bytes_left > 0)
  {
    uLong bytes_to_write;

    if (reader->volume_bytes_left == 0 && !unshield_reader_open_volume(reader, reader->volume + 1))
    {
      unshield_error("Failed to open volume %i to read %i more bytes",
                     reader->volume + 1, bytes_left);
      goto exit;
    }

    bytes_to_write = MIN(bytes_left, BUFFER_SIZE);

    if (!unshield_reader_read(reader, output_buffer, bytes_to_write))
    {
#if VERBOSE
      unshield_error("Failed to read %i bytes from input cabinet file %i", 
          bytes_to_write, file_descriptor->volume);
#endif
      goto exit;
    }

    bytes_left -= bytes_to_write;

    if (output && bytes_to_write != unshield_fwrite(unshield, output_buffer, 1, bytes_to_write, output))
    {
      unshield_error("Failed to write %i bytes to file '%s'", bytes_to_write, filename);
      goto exit;
    }

    total_written += bytes_to_write;
  }

  if (file_descriptor->expanded_size != total_written)
  {
    unshield_error("Expanded size expected to be %i, but was %i", 
        file_descriptor->expanded_size, total_written);
    goto exit;
  }

  success = close_output(unshield, &output, filename);
  
exit:
  unshield_reader_destroy(reader);
  FCLOSE(unshield, output);
  FREE(input_buffer);
  FREE(output_buffer);
  return success;
}/*}}}*/


