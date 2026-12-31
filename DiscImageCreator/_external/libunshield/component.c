#include "internal.h"
#include "log.h"
#include <stdlib.h>
#include <string.h>

int unshield_component_count(Unshield* unshield)
{
  Header* header = unshield->header_list;
  return header->component_count;
}

const char* unshield_component_name(Unshield* unshield, int index)
{
  Header* header = unshield->header_list;

  if (index >= 0 && index < header->component_count)
    return header->components[index]->name;
  else
    return NULL;
}

UnshieldComponent* unshield_component_new(Header* header, uint32_t offset)
{
  const uint32_t skip =
    (header->major_version == 0 || header->major_version == 5) ? 0x6c : 0x6b;
  /* name offset, skipped data, file group count and file group table offset */
  const size_t record_size = 4 + skip + 2 + 4;
  UnshieldComponent* self = NEW1(UnshieldComponent);
  uint8_t* p = unshield_header_get_buffer_checked(header, offset, record_size);
  uint32_t name_offset;
  uint32_t file_group_table_offset;
  unsigned i;

  if (!self)
    return NULL;

  if (!p)
  {
    unshield_error("Component descriptor (offset %08x) is out of bounds "
        "for header of %lu bytes", offset, (unsigned long)header->size);
    unshield_component_destroy(self);
    return NULL;
  }

  name_offset = READ_UINT32(p); p += 4;
  self->name = unshield_header_get_string(header, name_offset);
  if (name_offset && !self->name) /* An offset of zero means that there is no name */
  {
    unshield_error("Component name (offset %08x) is out of bounds", offset);
    unshield_component_destroy(self);
    return NULL;
  }

  p += skip;

  self->file_group_count = READ_UINT16(p); p += 2;
  file_group_table_offset = READ_UINT32(p); p += 4;

  if (self->file_group_count == 0)
    return self;

  p = file_group_table_offset
    ? unshield_header_get_buffer_checked(header, file_group_table_offset,
        (size_t)self->file_group_count * 4)
    : NULL;
  if (!p)
  {
    unshield_error("Table of %u file groups (offset %08x) is out of bounds",
        self->file_group_count, file_group_table_offset);
    unshield_component_destroy(self);
    return NULL;
  }

  self->file_group_names = NEW(const char*, self->file_group_count);
  if (!self->file_group_names)
  {
    unshield_component_destroy(self);
    return NULL;
  }

  for (i = 0; i < self->file_group_count; i++)
  {
    name_offset = READ_UINT32(p); p += 4;
    self->file_group_names[i] = unshield_header_get_string(header, name_offset);
    if (name_offset && !self->file_group_names[i])
    {
      unshield_error("File group name (component offset %08x) is out of bounds", offset);
      unshield_component_destroy(self);
      return NULL;
    }
  }

  return self;
}

void unshield_component_destroy(UnshieldComponent* self)
{
  if (self)
  {
    FREE(self->file_group_names);
    free(self);
  }
}


