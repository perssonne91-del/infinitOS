#include "pe64_loader.h"
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#define PE_OPTIONAL_HEADER_MIN_SIZE 112u
#define PE_IMPORT_DESCRIPTOR_SIZE 20u
#define PE_DIRECTORY_IMPORT 1u
#define PE_DIRECTORY_RELOCATION 5u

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
static void w64(uint8_t *p, uint64_t value) {
    for (unsigned i = 0; i < 8; ++i) p[i] = (uint8_t)(value >> (i * 8));
}
static int range_ok(size_t total, uint64_t offset, uint64_t length) {
    return offset <= total && length <= (uint64_t)total - offset;
}
static int image_range(const pe64_image *image, uint64_t offset, uint64_t length) {
    return offset <= image->image_size &&
           length <= (uint64_t)image->image_size - offset;
}
static int image_string(const uint8_t *mapped, const pe64_image *image,
                        uint64_t rva, const char **out) {
    if (!image_range(image, rva, 1)) return 0;
    const uint8_t *string = mapped + rva;
    uint64_t remaining = (uint64_t)image->image_size - rva;
    for (uint64_t i = 0; i < remaining; ++i) {
        if (!string[i]) {
            *out = (const char *)string;
            return 1;
        }
    }
    return 0;
}

const char *pe64_load_status_string(pe64_load_status status) {
    switch (status) {
    case PE64_LOAD_OK: return "ok";
    case PE64_LOAD_ARGUMENT: return "invalid argument";
    case PE64_LOAD_INVALID_IMAGE: return "invalid PE64 image";
    case PE64_LOAD_NO_SPACE: return "destination buffer too small";
    case PE64_LOAD_UNSUPPORTED_IMPORTS: return "import resolver not provided";
    case PE64_LOAD_BAD_IMPORTS: return "invalid import table";
    case PE64_LOAD_IMPORT_UNRESOLVED: return "import symbol unresolved";
    case PE64_LOAD_BAD_RELOCATIONS: return "invalid or unsupported relocation table";
    case PE64_LOAD_RELOCATION_REQUIRED: return "image needs relocations but has no relocation table";
    default: return "unknown loader error";
    }
}

static pe64_load_status apply_relocations(uint8_t *mapped,
        const pe64_image *image, uint32_t reloc_rva, uint32_t reloc_size,
        uint64_t delta) {
    if (!reloc_rva) return PE64_LOAD_OK;
    if (!image_range(image, reloc_rva, reloc_size) || reloc_size < 8)
        return PE64_LOAD_BAD_RELOCATIONS;

    uint64_t position = 0;
    while (position < reloc_size) {
        if (reloc_size - position < 8) return PE64_LOAD_BAD_RELOCATIONS;
        const uint8_t *block = mapped + reloc_rva + position;
        uint32_t page_rva = r32(block);
        uint32_t block_size = r32(block + 4);
        if (block_size < 8 || (block_size & 1u) ||
            block_size > reloc_size - position)
            return PE64_LOAD_BAD_RELOCATIONS;

        for (uint32_t offset = 8; offset < block_size; offset += 2) {
            uint16_t item = r16(block + offset);
            uint16_t type = item >> 12;
            uint64_t target = (uint64_t)page_rva + (item & 0x0fffu);
            if (!type) continue;
            if (type != 10 || !image_range(image, target, 8))
                return PE64_LOAD_BAD_RELOCATIONS;
            w64(mapped + target, r64(mapped + target) + delta);
        }
        position += block_size;
    }
    return PE64_LOAD_OK;
}

static pe64_load_status resolve_imports(uint8_t *mapped,
        const pe64_image *image, uint32_t import_rva, uint32_t import_size,
        const pe64_import_resolver *resolver) {
    if (!import_rva) return PE64_LOAD_OK;
    if (!resolver || !resolver->resolve) return PE64_LOAD_UNSUPPORTED_IMPORTS;
    if (!image_range(image, import_rva, import_size)) return PE64_LOAD_BAD_IMPORTS;

    uint64_t position = 0;
    while (position < import_size) {
        if (import_size - position < PE_IMPORT_DESCRIPTOR_SIZE)
            return PE64_LOAD_BAD_IMPORTS;
        const uint8_t *descriptor = mapped + import_rva + position;
        int empty = 1;
        for (unsigned i = 0; i < PE_IMPORT_DESCRIPTOR_SIZE; ++i) {
            if (descriptor[i]) {
                empty = 0;
                break;
            }
        }
        if (empty) return PE64_LOAD_OK;

        uint32_t lookup_rva = r32(descriptor);
        uint32_t library_rva = r32(descriptor + 12);
        uint32_t iat_rva = r32(descriptor + 16);
        if (!library_rva || !iat_rva) return PE64_LOAD_BAD_IMPORTS;
        const char *library;
        if (!image_string(mapped, image, library_rva, &library))
            return PE64_LOAD_BAD_IMPORTS;
        if (!lookup_rva) lookup_rva = iat_rva;

        uint64_t offset = 0;
        for (;;) {
            uint64_t lookup_address = (uint64_t)lookup_rva + offset;
            uint64_t iat_address = (uint64_t)iat_rva + offset;
            if (!image_range(image, lookup_address, 8) ||
                !image_range(image, iat_address, 8))
                return PE64_LOAD_BAD_IMPORTS;
            uint64_t item = r64(mapped + lookup_address);
            if (!item) break;

            pe64_import_request request;
            request.library = library;
            request.symbol = NULL;
            request.ordinal = 0;
            request.by_ordinal = 0;
            if (item & PE64_ORDINAL_FLAG64) {
                request.by_ordinal = 1;
                request.ordinal = (uint16_t)(item & 0xffffu);
            } else {
                if (item > UINT32_MAX) return PE64_LOAD_BAD_IMPORTS;
                uint64_t hint_name = (uint64_t)(uint32_t)item;
                if (!image_range(image, hint_name, 3) ||
                    !image_string(mapped, image, hint_name + 2, &request.symbol))
                    return PE64_LOAD_BAD_IMPORTS;
            }

            uint64_t address = resolver->resolve(&request, resolver->context);
            if (!address) return PE64_LOAD_IMPORT_UNRESOLVED;
            w64(mapped + iat_address, address);
            offset += 8;
        }
        position += PE_IMPORT_DESCRIPTOR_SIZE;
    }
    return PE64_LOAD_OK;
}

pe64_load_status pe64_map_image_ex(const void *file, size_t file_size,
        void *memory, size_t memory_capacity, uint64_t mapped_base,
        const pe64_import_resolver *resolver, uint64_t *entry_point) {
    pe64_image image;
    const uint8_t *bytes;
    uint8_t *mapped;
    uint32_t nt, optional, optional_size, directory_count;
    uint32_t import_rva = 0, import_size = 0;
    uint32_t reloc_rva = 0, reloc_size = 0;
    uint64_t delta;

    if (!file || !memory || !entry_point) return PE64_LOAD_ARGUMENT;
    if (pe64_inspect(file, file_size, &image) != PE64_OK)
        return PE64_LOAD_INVALID_IMAGE;
    if (memory_capacity < image.image_size) return PE64_LOAD_NO_SPACE;

    bytes = (const uint8_t *)file;
    mapped = (uint8_t *)memory;
    nt = r32(bytes + 0x3c);
    optional = nt + 24u;
    optional_size = r16(bytes + nt + 20u);
    if (optional_size < PE_OPTIONAL_HEADER_MIN_SIZE)
        return PE64_LOAD_INVALID_IMAGE;
    directory_count = r32(bytes + optional + 108u);
    if (directory_count > (optional_size - PE_OPTIONAL_HEADER_MIN_SIZE) / 8u)
        return PE64_LOAD_INVALID_IMAGE;
    const uint8_t *directories = bytes + optional + PE_OPTIONAL_HEADER_MIN_SIZE;

    if (directory_count > PE_DIRECTORY_IMPORT) {
        import_rva = r32(directories + PE_DIRECTORY_IMPORT * 8u);
        import_size = r32(directories + PE_DIRECTORY_IMPORT * 8u + 4u);
        if (!import_rva != !import_size) return PE64_LOAD_BAD_IMPORTS;
    }
    if (directory_count > PE_DIRECTORY_RELOCATION) {
        reloc_rva = r32(directories + PE_DIRECTORY_RELOCATION * 8u);
        reloc_size = r32(directories + PE_DIRECTORY_RELOCATION * 8u + 4u);
        if (!reloc_rva != !reloc_size) return PE64_LOAD_BAD_RELOCATIONS;
    }
    if (import_rva && (!resolver || !resolver->resolve))
        return PE64_LOAD_UNSUPPORTED_IMPORTS;

    delta = mapped_base - image.image_base;
    if (delta && (!reloc_rva || !reloc_size))
        return PE64_LOAD_RELOCATION_REQUIRED;
    if (image.entry_point_rva >= image.image_size ||
        mapped_base > UINT64_MAX - image.entry_point_rva)
        return PE64_LOAD_INVALID_IMAGE;

    memset(mapped, 0, image.image_size);
    memcpy(mapped, bytes, image.headers_size);
    uint32_t section_table = optional + optional_size;
    for (uint32_t i = 0; i < image.section_count; ++i) {
        const uint8_t *section = bytes + section_table + i * 40u;
        uint32_t raw_offset = r32(section + 20u);
        uint32_t raw_size = r32(section + 16u);
        uint32_t virtual_address = r32(section + 12u);
        if (raw_size) {
            if (!range_ok(file_size, raw_offset, raw_size) ||
                !image_range(&image, virtual_address, raw_size))
                return PE64_LOAD_INVALID_IMAGE;
            memcpy(mapped + virtual_address, bytes + raw_offset, raw_size);
        }
    }

    pe64_load_status status = apply_relocations(mapped, &image, reloc_rva,
                                                reloc_size, delta);
    if (status != PE64_LOAD_OK) return status;
    if (import_rva) {
        status = resolve_imports(mapped, &image, import_rva, import_size, resolver);
        if (status != PE64_LOAD_OK) return status;
    }

    *entry_point = mapped_base + image.entry_point_rva;
    return PE64_LOAD_OK;
}

pe64_load_status pe64_map_image(const void *file, size_t file_size,
        void *memory, size_t memory_capacity, uint64_t mapped_base,
        uint64_t *entry_point) {
    return pe64_map_image_ex(file, file_size, memory, memory_capacity,
                             mapped_base, NULL, entry_point);
}
