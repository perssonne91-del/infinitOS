#ifndef INFINITOS_VFS_H
#define INFINITOS_VFS_H

#include <stddef.h>
#include <stdint.h>

#define VFS_MAX_FILES 32
#define VFS_MAX_PATH 128
#define VFS_MAX_MATCHES 32

typedef struct {
    char path[VFS_MAX_PATH];
    const uint8_t *data;
    size_t size;
} vfs_file;

typedef struct {
    char path[VFS_MAX_PATH];
} vfs_match;

void vfs_reset(void);
int vfs_register(const char *path, const void *data, size_t size);
const vfs_file *vfs_get(const char *path);
size_t vfs_count(void);
const vfs_file *vfs_at(size_t index);
size_t vfs_index_search(const char *query, vfs_match *matches, size_t capacity);

#endif
