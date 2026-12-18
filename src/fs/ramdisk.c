#include "ramdisk.h"
#include "vfs.h"

static const uint8_t limine_conf[] =
    "timeout: 3\n\n/infinitOS (development)\n"
    "    protocol: limine\n    path: boot():/boot/kernel.elf\n";
static const uint8_t readme[] =
    "infinitOS x86-64 development preview\n"
    "Original kernel; applications and installers remain under development.\n";

int ramdisk_init(void) {
    vfs_reset();
    if (!vfs_register("/boot/limine.conf", limine_conf, sizeof limine_conf - 1))
        return 0;
    if (!vfs_register("/docs/readme.txt", readme, sizeof readme - 1))
        return 0;
    return 1;
}
