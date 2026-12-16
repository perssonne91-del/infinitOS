#ifndef INFINITOS_PE64_H
#define INFINITOS_PE64_H

#include <stddef.h>
#include <stdint.h>

#define PE64_MAX_SECTIONS 96u

typedef enum {
    PE64_OK = 0,
    PE64_ERR_ARGUMENT,
    PE64_ERR_DOS_SIGNATURE,
    PE64_ERR_NT_SIGNATURE,
    PE64_ERR_MACHINE,
    PE64_ERR_OPTIONAL_HEADER,
    PE64_ERR_SECTION_COUNT,
    PE64_ERR_TRUNCATED,
    PE64_ERR_ALIGNMENT,
    PE64_ERR_IMAGE_BOUNDS
} pe64_status;

typedef struct {
    uint32_t virtual_address;
    uint32_t virtual_size;
    uint32_t raw_offset;
    uint32_t raw_size;
    uint32_t characteristics;
} pe64_section;

typedef struct {
    uint64_t image_base;
    uint32_t entry_point_rva;
    uint32_t image_size;
    uint32_t headers_size;
    uint32_t section_alignment;
    uint32_t file_alignment;
    uint16_t section_count;
    pe64_section sections[PE64_MAX_SECTIONS];
} pe64_image;

/*
 * Validates a Windows x86-64 PE32+ image without mapping or executing it.
 * All offsets are checked against file_size before they are read.
 */
pe64_status pe64_inspect(const void *file, size_t file_size, pe64_image *out);
const char *pe64_status_string(pe64_status status);

#endif
