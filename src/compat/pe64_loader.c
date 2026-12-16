#include "pe64_loader.h"
#include <stdint.h>
#include <stddef.h>
#include <string.h>

static uint16_t r16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}
static uint32_t r32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint64_t r64(const uint8_t *p) {
    return (uint64_t)r32(p) | ((uint64_t)r32(p + 4) << 32);
}
static void w64(uint8_t *p, uint64_t v) {
    for (unsigned i = 0; i < 8; ++i) p[i] = (uint8_t)(v >> (i * 8));
}
static int range_ok(size_t total, uint64_t offset, uint64_t length) {
    return offset <= total && length <= (uint64_t)total - offset;
}

const char *pe64_load_status_string(pe64_load_status s) {
    switch (s) {
    case PE64_LOAD_OK: return "ok";
    case PE64_LOAD_ARGUMENT: return "invalid argument";
    case PE64_LOAD_INVALID_IMAGE: return "invalid PE64 image";
    case PE64_LOAD_NO_SPACE: return "destination buffer too small";
    case PE64_LOAD_UNSUPPORTED_IMPORTS: return "image imports DLLs; import resolver not implemented";
    case PE64_LOAD_BAD_RELOCATIONS: return "invalid or unsupported relocation table";
    case PE64_LOAD_RELOCATION_REQUIRED: return "image needs relocations but has no relocation table";
    default: return "unknown loader error";
    }
}

/*
 * This is a bounded image mapper, not a Windows process loader. It deliberately
 * rejects imports and supports only IMAGE_REL_BASED_DIR64 relocations.
 */
pe64_load_status pe64_map_image(const void *file, size_t file_size,
                                void *memory, size_t capacity,
                                uint64_t mapped_base, uint64_t *entry_point) {
    pe64_image image;
    const uint8_t *bytes;
    uint8_t *mapped;
    uint32_t nt, optional, optional_size, directory_count, directories;
    uint32_t import_rva = 0, import_size = 0;
    uint32_t reloc_rva = 0, reloc_size = 0;
    uint64_t delta;

    if (!file || !memory || !entry_point) return PE64_LOAD_ARGUMENT;
    if (pe64_inspect(file, file_size, &image) != PE64_OK)
        return PE64_LOAD_INVALID_IMAGE;
    if (capacity < image.image_size) return PE64_LOAD_NO_SPACE;

    bytes = (const uint8_t *)file;
    mapped = (uint8_t *)memory;
    nt = r32(bytes + 0x3c);
    optional = nt + 24u;
    optional_size = r16(bytes + nt + 20u);

    /* pe64_inspect checks the fixed PE32+ header; validate directory bounds
       separately before reading any optional-header data-directory entries. */
    if (optional_size < 112u) return PE64_LOAD_INVALID_IMAGE;
    directory_count = r32(bytes + optional + 108u);
    if (directory_count > (optional_size - 112u) / 8u)
        return PE64_LOAD_INVALID_IMAGE;
    directories = optional + 112u;

    if (directory_count > 1u) {
        import_rva = r32(bytes + directories + 8u);
        import_size = r32(bytes + directories + 12u);
        if ((import_rva == 0u) != (import_size == 0u))
            return PE64_LOAD_INVALID_IMAGE;
        if (import_rva && import_size)
            return PE64_LOAD_UNSUPPORTED_IMPORTS;
    }
    if (directory_count > 5u) {
        reloc_rva = r32(bytes + directories + 5u * 8u);
        reloc_size = r32(bytes + directories + 5u * 8u + 4u);
        if ((reloc_rva == 0u) != (reloc_size == 0u))
            return PE64_LOAD_BAD_RELOCATIONS;
    }

    delta = mapped_base - image.image_base;
    if (delta && (!reloc_rva || !reloc_size))
        return PE64_LOAD_RELOCATION_REQUIRED;
    if (image.entry_point_rva >= image.image_size ||
        mapped_base > UINT64_MAX - image.entry_point_rva)
        return PE64_LOAD_INVALID_IMAGE;

    memset(mapped, 0, image.image_size);
    memcpy(mapped, bytes, image.headers_size);

    {
        uint32_t section_table = optional + optional_size;
        for (uint32_t i = 0; i < image.section_count; ++i) {
            const uint8_t *section = bytes + section_table + i * 40u;
            uint32_t raw_offset = r32(section + 20u);
            uint32_t raw_size = r32(section + 16u);
            uint32_t virtual_address = r32(section + 12u);
            if (raw_size) {
                if (!range_ok(file_size, raw_offset, raw_size) ||
                    !range_ok(image.image_size, virtual_address, raw_size))
                    return PE64_LOAD_INVALID_IMAGE;
                memcpy(mapped + virtual_address, bytes + raw_offset, raw_size);
            }
        }
    }

    if (reloc_rva) {
        uint32_t position = 0;
        if (reloc_size < 8u ||
            !range_ok(image.image_size, reloc_rva, reloc_size))
            return PE64_LOAD_BAD_RELOCATIONS;

        while (position < reloc_size) {
            uint8_t *block;
            uint32_t page_rva, block_size;
            if (reloc_size - position < 8u)
                return PE64_LOAD_BAD_RELOCATIONS;
            block = mapped + reloc_rva + position;
            page_rva = r32(block);
            block_size = r32(block + 4u);
            if (block_size < 8u || (block_size & 1u) ||
                block_size > reloc_size - position)
                return PE64_LOAD_BAD_RELOCATIONS;

            for (uint32_t offset = 8u; offset < block_size; offset += 2u) {
                uint16_t item = r16(block + offset);
                uint16_t type = item >> 12;
                uint32_t target_rva = page_rva + (item & 0x0fffu);
                if (type == 0u) continue; /* IMAGE_REL_BASED_ABSOLUTE */
                if (type != 10u ||
                    !range_ok(image.image_size, target_rva, 8u))
                    return PE64_LOAD_BAD_RELOCATIONS;
                w64(mapped + target_rva, r64(mapped + target_rva) + delta);
            }
            position += block_size;
        }
    }

    *entry_point = mapped_base + image.entry_point_rva;
    return PE64_LOAD_OK;
}
