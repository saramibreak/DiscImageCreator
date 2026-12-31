#include "internal.h"
#include "log.h"
#include <stdlib.h>
#include <string.h>

#define VERBOSE 1

/* The public struct, and what is only used inside the library */
typedef struct
{
  UnshieldFileGroup file_group; /* must be first */
  const char* folder;
} FileGroup;

#define FOLDER_OFFSET_V5 0x58

UnshieldFileGroup* unshield_file_group_new(Header* header, uint32_t offset)/*{{{*/
{
  /* Major versions 0-5 use a 0x54-byte group record; later versions use
     0x1e, so requiring 0x54 would reject valid records that end near the
     header boundary. */
  const size_t record_size = (header->major_version <= 5) ? 0x54 : 0x1e;
  FileGroup* group = NEW1(FileGroup);
  UnshieldFileGroup* self = group ? &group->file_group : NULL;
  uint8_t* p = unshield_header_get_buffer_checked(header, offset, record_size);
  uint32_t name_offset;

  if (!self)
    return NULL;

#if VERBOSE
  unshield_trace("File group descriptor offset: %08x", offset);
#endif

  if (!p)
  {
    unshield_error("File group descriptor (offset %08x) is out of bounds "
        "for header of %lu bytes", offset, (unsigned long)header->size);
    unshield_file_group_destroy(self);
    return NULL;
  }

  name_offset = READ_UINT32(p); p += 4;
  self->name = unshield_header_get_string(header, name_offset);
  if (name_offset && !self->name) /* An offset of zero means that there is no name */
  {
    unshield_error("File group name (offset %08x) is out of bounds", offset);
    unshield_file_group_destroy(self);
    return NULL;
  }

  if (header->major_version <= 5)
    p += 0x48;
  else
    p += 0x12;

  self->first_file = READ_INT32(p); p += 4;
  self->last_file  = READ_INT32(p); p += 4;

  if (header->major_version <= 5 &&
      (p = unshield_header_get_buffer_checked(header, (uint64_t)offset + FOLDER_OFFSET_V5, 4)) != NULL)
  {
    uint32_t folder_offset = READ_UINT32(p);
    if (folder_offset)
      group->folder = unshield_header_get_string(header, folder_offset);
  }

#if VERBOSE
  unshield_trace("File group %08x first file = %i, last file = %i", 
      offset, self->first_file, self->last_file);
#endif

  return self;
}/*}}}*/

void unshield_file_group_destroy(UnshieldFileGroup* self)/*{{{*/
{
  FREE(self);
}/*}}}*/

const char* unshield_file_group_folder(const UnshieldFileGroup* self)
{
  return ((const FileGroup*)self)->folder;
}

int unshield_file_group_count(Unshield* unshield)/*{{{*/
{
  Header* header = unshield->header_list;
  return header->file_group_count;
}/*}}}*/

UnshieldFileGroup* unshield_file_group_get(Unshield* unshield, int index)
{
  Header* header = unshield->header_list;

  if (index >= 0 && index < header->file_group_count)
    return header->file_groups[index];
  else
    return NULL;
}

UnshieldFileGroup* unshield_file_group_find(Unshield* unshield, const char* name)
{
  Header* header = unshield->header_list;
  int i;

  for (i = 0; i < header->file_group_count; i++)
  {
    if (header->file_groups[i]->name && STREQ(header->file_groups[i]->name, name))
      return header->file_groups[i];
  }

  return NULL;
}

const char* unshield_file_group_name(Unshield* unshield, int index)/*{{{*/
{
  Header* header = unshield->header_list;

  if (index >= 0 && index < header->file_group_count)
    return header->file_groups[index]->name;
  else
    return NULL;
}/*}}}*/

