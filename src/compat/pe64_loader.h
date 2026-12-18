#ifndef INFINITOS_PE64_LOADER_H
#define INFINITOS_PE64_LOADER_H
#include "pe64.h"

#define PE64_ORDINAL_FLAG64 (1ull << 63)

typedef enum {
    PE64_LOAD_OK = 0,
    PE64_LOAD_ARGUMENT,
    PE64_LOAD_INVALID_IMAGE,
    PE64_LOAD_NO_SPACE,
    PE64_LOAD_UNSUPPORTED_IMPORTS,
    PE64_LOAD_BAD_IMPORTS,
    PE64_LOAD_IMPORT_UNRESOLVED,
    PE64_LOAD_BAD_RELOCATIONS,
    PE64_LOAD_RELOCATION_REQUIRED
} pe64_load_status;

typedef struct {
    const char *library;
    const char *symbol;
    uint16_t ordinal;
    int by_ordinal;
} pe64_import_request;

typedef uint64_t (*pe64_import_resolve_fn)(const pe64_import_request *request,
                                           void *context);

typedef struct {
    pe64_import_resolve_fn resolve;
    void *context;
} pe64_import_resolver;

pe64_load_status pe64_map_image_ex(const void *file, size_t file_size,
    void *memory, size_t memory_capacity, uint64_t mapped_base,
    const pe64_import_resolver *resolver, uint64_t *entry_point);
pe64_load_status pe64_map_image(const void *file, size_t file_size,
    void *memory, size_t memory_capacity, uint64_t mapped_base,
    uint64_t *entry_point);
const char *pe64_load_status_string(pe64_load_status status);

#endif
