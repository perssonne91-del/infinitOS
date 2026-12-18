#include "../src/fs/vfs.h"
#include "../src/fs/ramdisk.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const uint8_t boot_data[] = "timeout: 3\n";
static const uint8_t readme_data[] = "infinitOS\n";
static const uint8_t security_data[] = "sandbox\n";

int main(void) {
    vfs_reset();
    assert(vfs_count() == 0);
    assert(vfs_register("/boot/limine.conf", boot_data, sizeof boot_data - 1));
    assert(vfs_register("/docs/readme.txt", readme_data, sizeof readme_data - 1));
    assert(vfs_register("/docs/security.txt", security_data, sizeof security_data - 1));
    assert(vfs_count() == 3);
    assert(!vfs_register("/docs/readme.txt", readme_data, sizeof readme_data - 1));
    assert(!vfs_register("relative", readme_data, sizeof readme_data - 1));
    assert(!vfs_register("/docs/../secret", readme_data, sizeof readme_data - 1));

    const vfs_file *file = vfs_get("/BOOT/LIMINE.CONF");
    assert(file && file->size == sizeof boot_data - 1);
    assert(memcmp(file->data, boot_data, file->size) == 0);
    assert(vfs_at(3) == 0);

    vfs_match matches[VFS_MAX_MATCHES];
    assert(vfs_index_search("DOC", matches, VFS_MAX_MATCHES) == 2);
    assert(strcmp(matches[0].path, "/docs/readme.txt") == 0);
    assert(strcmp(matches[1].path, "/docs/security.txt") == 0);
    assert(vfs_index_search("limine", matches, VFS_MAX_MATCHES) == 1);
    assert(strcmp(matches[0].path, "/boot/limine.conf") == 0);
    assert(vfs_index_search("DOC", 0, 0) == 2);
    assert(vfs_index_search("", matches, VFS_MAX_MATCHES) == 0);
    assert(vfs_index_search("missing", matches, VFS_MAX_MATCHES) == 0);

    assert(ramdisk_init());
    assert(vfs_count() == 2);
    file = vfs_get("/boot/limine.conf");
    assert(file && file->size > 0);
    assert(vfs_index_search("README", matches, VFS_MAX_MATCHES) == 1);

    puts("VFS and ramdisk tests passed (registration, lookup and index search).");
    return 0;
}
