#include "../src/compat/pe64_loader.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

static void w16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}
static void w32(uint8_t *p, uint32_t v) {
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8u * i));
}
static void w64(uint8_t *p, uint64_t v) {
    w32(p, (uint32_t)v);
    w32(p + 4, (uint32_t)(v >> 32));
}
static uint64_t r64(const uint8_t *p) {
    uint64_t value = 0;
    for (unsigned i = 0; i < 8; ++i) value |= (uint64_t)p[i] << (8u * i);
    return value;
}
static void make_image(uint8_t *b) {
    memset(b, 0, 1024);
    b[0] = 'M';
    b[1] = 'Z';
    w32(b + 0x3c, 0x80);
    w32(b + 0x80, 0x4550);
    w16(b + 0x84, 0x8664);
    w16(b + 0x86, 1);
    w16(b + 0x94, 240);
    uint8_t *o = b + 0x98;
    w16(o, 0x20b);
    w32(o + 16, 0x1000);
    w64(o + 24, 0x140000000ull);
    w32(o + 32, 0x1000);
    w32(o + 36, 0x200);
    w32(o + 56, 0x2000);
    w32(o + 60, 0x200);
    w32(o + 108, 16);
    uint8_t *s = o + 240;
    memcpy(s, ".text", 5);
    w32(s + 8, 0x100);
    w32(s + 12, 0x1000);
    w32(s + 16, 0x200);
    w32(s + 20, 0x200);
    b[0x200] = 0xC3;
}
static void add_imports(uint8_t *b) {
    uint8_t *o = b + 0x98;
    w32(o + 112 + 8, 0x1100);
    w32(o + 112 + 12, 20);
    uint8_t *descriptor = b + 0x300;
    w32(descriptor, 0x1140);
    w32(descriptor + 12, 0x1120);
    w32(descriptor + 16, 0x1160);
    memcpy(b + 0x320, "TESTDLL.dll", 12);
    w64(b + 0x340, 0x1180);
    w64(b + 0x348, PE64_ORDINAL_FLAG64 | 7);
    w64(b + 0x350, 0);
    w16(b + 0x380, 0);
    memcpy(b + 0x382, "Function", 9);
}
static void add_relocation(uint8_t *b, uint16_t type) {
    uint8_t *o = b + 0x98;
    w64(b + 0x200, 0x140001000ull);
    w32(b + 0x280, 0x1000);
    w32(b + 0x284, 10);
    w16(b + 0x288, type);
    w32(o + 112 + 5 * 8, 0x1080);
    w32(o + 112 + 5 * 8 + 4, 10);
}
static uint64_t resolve_test(const pe64_import_request *request, void *context) {
    int *calls = (int *)context;
    ++*calls;
    assert(strcmp(request->library, "TESTDLL.dll") == 0);
    if (request->by_ordinal) {
        assert(request->ordinal == 7);
        return 0x2222;
    }
    assert(strcmp(request->symbol, "Function") == 0);
    return 0x1111;
}
static uint64_t resolve_zero(const pe64_import_request *request, void *context) {
    (void)request;
    (void)context;
    return 0;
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

    w32(file + 0x98 + 108, 17);
    assert(pe64_map_image(file, sizeof file, memory, sizeof memory,
                          0x140000000ull, &entry) == PE64_LOAD_INVALID_IMAGE);

    make_image(file);
    w32(file + 0x98 + 112 + 8, 0x1100);
    w32(file + 0x98 + 112 + 12, 20);
    assert(pe64_map_image(file, sizeof file, memory, sizeof memory,
                          0x140000000ull, &entry) == PE64_LOAD_UNSUPPORTED_IMPORTS);

    make_image(file);
    add_imports(file);
    int calls = 0;
    pe64_import_resolver resolver = { resolve_test, &calls };
    assert(pe64_map_image_ex(file, sizeof file, memory, sizeof memory,
                             0x140000000ull, &resolver, &entry) == PE64_LOAD_OK);
    assert(calls == 2);
    assert(r64(memory + 0x1160) == 0x1111);
    assert(r64(memory + 0x1168) == 0x2222);

    make_image(file);
    add_imports(file);
    pe64_import_resolver unresolved = { resolve_zero, NULL };
    assert(pe64_map_image_ex(file, sizeof file, memory, sizeof memory,
                             0x140000000ull, &unresolved, &entry) ==
           PE64_LOAD_IMPORT_UNRESOLVED);

    make_image(file);
    add_imports(file);
    w32(file + 0x300 + 12, 0x1f000);
    assert(pe64_map_image_ex(file, sizeof file, memory, sizeof memory,
                             0x140000000ull, &resolver, &entry) ==
           PE64_LOAD_BAD_IMPORTS);

    make_image(file);
    add_relocation(file, 0xA000);
    assert(pe64_map_image(file, sizeof file, memory, sizeof memory,
                          0x140002000ull, &entry) == PE64_LOAD_OK);
    assert(r64(memory + 0x1000) == 0x140003000ull);

    make_image(file);
    add_relocation(file, 0x3000);
    assert(pe64_map_image(file, sizeof file, memory, sizeof memory,
                          0x140002000ull, &entry) == PE64_LOAD_BAD_RELOCATIONS);

    make_image(file);
    assert(pe64_map_image(file, sizeof file, memory, sizeof memory,
                          0x140002000ull, &entry) == PE64_LOAD_RELOCATION_REQUIRED);

    uint8_t *executable = mmap(NULL, 8192, PROT_READ | PROT_WRITE | PROT_EXEC,
                               MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    assert(executable != MAP_FAILED);
    make_image(file);
    w64(file + 0x98 + 24, (uint64_t)(uintptr_t)executable);
    file[0x200] = 0xB8;
    file[0x201] = 42;
    file[0x202] = 0;
    file[0x203] = 0;
    file[0x204] = 0;
    file[0x205] = 0xC3;
    assert(pe64_map_image(file, sizeof file, executable, 8192,
                          (uint64_t)(uintptr_t)executable, &entry) == PE64_LOAD_OK);
    uint64_t (*function)(void) = (uint64_t (*)(void))(uintptr_t)entry;
    assert(function() == 42);
    assert(munmap(executable, 8192) == 0);

    puts("PE64 mapper tests passed (mapping, imports and synthetic execution).");
    return 0;
}
