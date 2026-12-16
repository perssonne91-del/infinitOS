#ifndef INFINITOS_PE64_LOADER_H
#define INFINITOS_PE64_LOADER_H
#include "pe64.h"
typedef enum {
 PE64_LOAD_OK=0, PE64_LOAD_ARGUMENT, PE64_LOAD_INVALID_IMAGE,
 PE64_LOAD_NO_SPACE, PE64_LOAD_UNSUPPORTED_IMPORTS,
 PE64_LOAD_BAD_RELOCATIONS, PE64_LOAD_RELOCATION_REQUIRED
} pe64_load_status;
/* Maps a PE32+ AMD64 image into caller-owned memory. This does not execute it.
 * Images with imports are rejected until an import resolver/runtime exists.
 * mapped_base is the virtual address at which the supplied buffer will run. */
pe64_load_status pe64_map_image(const void *file, size_t file_size,
 void *memory, size_t memory_capacity, uint64_t mapped_base,
 uint64_t *entry_point);
const char *pe64_load_status_string(pe64_load_status status);
#endif
