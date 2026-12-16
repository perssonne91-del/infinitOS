#include "../src/compat/pe64_loader.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void w16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
}
static void w32(uint8_t *p, uint32_t v) {
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8u * i));
}
static void w64(uint8_t *p, uint64_t v) {
    w32(p, (uint32_t)v); w32(p + 4, (uint32_t)(v >> 32));
}
static void make_image(uint8_t *b) {
    memset(b, 0, 1024);
    b[0] = 'M'; b[1] = 'Z';
    w32(b + 0x3c, 0x80); w32(b + 0x80, 0x4550);
    w16(b + 0x84, 0x8664); w16(b + 0x86, 1); w16(b + 0x94, 240);
    uint8_t *o = b + 0x98;
    w16(o, 0x20b); w32(o + 16, 0x1000); w64(o + 24, 0x140000000ull);
    w32(o + 32, 0x1000); w32(o + 36, 0x200);
    w32(o + 56, 0x2000); w32(o + 60, 0x200); w32(o + 108, 16);
    uint8_t *s = o + 240;
    memcpy(s, ".text", 5); w32(s + 8, 0x100); w32(s + 12, 0x1000);
    w32(s + 16, 0x200); w32(s + 20, 0x200);
    b[0x200] = 0xC3;
}

int main(void) {
    uint8_t file[1024], memory[8192];
    uint64_t entry = 0;

    make_image(file);
    assert(pe64_map_image(file, sizeof file, memory, sizeof memory,
                          0x140000000ull, &entry) == PE64_LOAD_OK);
    assert(entry == 0x140001000ull && memory[0x1000] == 0xC3);

    assert(pe64_map_image(file, sizeof file, memory, 16,
                          0x140000000ull, &entry) == PE64_LOAD_NO_SPACE);

    /* A directory count exceeding the optional-header capacity is rejected. */
    w32(file + 0x98 + 108, 17);
    assert(pe64_map_image(file, sizeof file, memory, sizeof memory,
                          0x140000000ull, &entry) == PE64_LOAD_INVALID_IMAGE);

    make_image(file);
    /* Imports are refused instead of producing a partially usable image. */
    w32(file + 0x98 + 112 + 8, 0x1100);
    w32(file + 0x98 + 112 + 12, 20);
    assert(pe64_map_image(file, sizeof file, memory, sizeof memory,
                          0x140000000ull, &entry) == PE64_LOAD_UNSUPPORTED_IMPORTS);

    puts("PE64 mapper tests passed (mapping only; no process execution).");
    return 0;
}
