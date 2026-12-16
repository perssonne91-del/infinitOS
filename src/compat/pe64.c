#include "pe64.h"

#define PE_DOS_MIN_SIZE 64u
#define PE_FILE_HEADER_SIZE 20u
#define PE_SECTION_HEADER_SIZE 40u
#define PE_OPTIONAL_HEADER_MIN_SIZE 112u
#define PE_MACHINE_AMD64 0x8664u
#define PE_MAGIC_PE32_PLUS 0x020bu

static uint16_t u16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}
static uint32_t u32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint64_t u64(const uint8_t *p) {
    return (uint64_t)u32(p) | ((uint64_t)u32(p + 4) << 32);
}
static int range_ok(size_t total, uint64_t offset, uint64_t length) {
    return offset <= total && length <= (uint64_t)total - offset;
}
static int power_of_two(uint32_t n) {
    return n && !(n & (n - 1u));
}

const char *pe64_status_string(pe64_status s) {
    switch (s) {
    case PE64_OK: return "ok";
    case PE64_ERR_ARGUMENT: return "invalid argument";
    case PE64_ERR_DOS_SIGNATURE: return "invalid DOS signature";
    case PE64_ERR_NT_SIGNATURE: return "invalid PE signature";
    case PE64_ERR_MACHINE: return "not an AMD64 image";
    case PE64_ERR_OPTIONAL_HEADER: return "invalid PE32+ optional header";
    case PE64_ERR_SECTION_COUNT: return "unsupported section count";
    case PE64_ERR_TRUNCATED: return "truncated or out-of-file data";
    case PE64_ERR_ALIGNMENT: return "invalid image alignment";
    case PE64_ERR_IMAGE_BOUNDS: return "section exceeds image bounds";
    default: return "unknown PE error";
    }
}

pe64_status pe64_inspect(const void *data, size_t size, pe64_image *out) {
    const uint8_t *b = (const uint8_t *)data;
    uint32_t nt, opt, section_table, opt_size, section_count;
    uint32_t file_align, section_align, image_size, headers_size;
    uint64_t image_base;

    if (!data || !out) return PE64_ERR_ARGUMENT;
    if (size < PE_DOS_MIN_SIZE) return PE64_ERR_TRUNCATED;
    if (b[0] != 'M' || b[1] != 'Z') return PE64_ERR_DOS_SIGNATURE;

    nt = u32(b + 0x3c);
    if (!range_ok(size, nt, 4u + PE_FILE_HEADER_SIZE))
        return PE64_ERR_TRUNCATED;
    if (u32(b + nt) != 0x00004550u) return PE64_ERR_NT_SIGNATURE;
    if (u16(b + nt + 4) != PE_MACHINE_AMD64) return PE64_ERR_MACHINE;

    section_count = u16(b + nt + 6);
    opt_size = u16(b + nt + 20);
    if (!section_count || section_count > PE64_MAX_SECTIONS)
        return PE64_ERR_SECTION_COUNT;

    opt = nt + 4u + PE_FILE_HEADER_SIZE;
    if (opt_size < PE_OPTIONAL_HEADER_MIN_SIZE ||
        !range_ok(size, opt, opt_size))
        return PE64_ERR_OPTIONAL_HEADER;
    if (u16(b + opt) != PE_MAGIC_PE32_PLUS)
        return PE64_ERR_OPTIONAL_HEADER;

    image_base = u64(b + opt + 24);
    section_align = u32(b + opt + 32);
    file_align = u32(b + opt + 36);
    image_size = u32(b + opt + 56);
    headers_size = u32(b + opt + 60);

    if (!power_of_two(file_align) || !power_of_two(section_align) ||
        file_align > section_align || file_align > 65536u ||
        section_align < file_align)
        return PE64_ERR_ALIGNMENT;
    if (!image_size || !headers_size || headers_size > size ||
        headers_size > image_size || image_size < section_align)
        return PE64_ERR_IMAGE_BOUNDS;

    section_table = opt + opt_size;
    if (!range_ok(size, section_table,
                  (uint64_t)section_count * PE_SECTION_HEADER_SIZE))
        return PE64_ERR_TRUNCATED;

    out->image_base = image_base;
    out->entry_point_rva = u32(b + opt + 16);
    out->image_size = image_size;
    out->headers_size = headers_size;
    out->section_alignment = section_align;
    out->file_alignment = file_align;
    out->section_count = (uint16_t)section_count;

    for (uint32_t i = 0; i < section_count; ++i) {
        const uint8_t *s = b + section_table + i * PE_SECTION_HEADER_SIZE;
        uint32_t vsize = u32(s + 8);
        uint32_t va = u32(s + 12);
        uint32_t raw_size = u32(s + 16);
        uint32_t raw_offset = u32(s + 20);
        uint32_t span = vsize > raw_size ? vsize : raw_size;

        if (raw_size && !range_ok(size, raw_offset, raw_size))
            return PE64_ERR_TRUNCATED;
        if (span && ((uint64_t)va + span > image_size ||
                     va < headers_size))
            return PE64_ERR_IMAGE_BOUNDS;
        if (va && (va % section_align) != 0)
            return PE64_ERR_ALIGNMENT;
        if (raw_size && (raw_offset % file_align) != 0)
            return PE64_ERR_ALIGNMENT;

        out->sections[i].virtual_address = va;
        out->sections[i].virtual_size = vsize;
        out->sections[i].raw_offset = raw_offset;
        out->sections[i].raw_size = raw_size;
        out->sections[i].characteristics = u32(s + 36);
    }
    return PE64_OK;
}
