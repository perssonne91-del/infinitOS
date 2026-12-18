#include "vfs.h"

static vfs_file files[VFS_MAX_FILES];
static size_t file_count;

static size_t string_length(const char *string) {
    size_t length = 0;
    while (string[length]) ++length;
    return length;
}
static char lower_ascii(char c) {
    return c >= 'A' && c <= 'Z' ? (char)(c + ('a' - 'A')) : c;
}
static int equal_ci(const char *left, const char *right) {
    while (*left && *right) {
        if (lower_ascii(*left) != lower_ascii(*right)) return 0;
        ++left;
        ++right;
    }
    return *left == *right;
}
static int contains_ci(const char *text, const char *query) {
    if (!*query) return 0;
    for (; *text; ++text) {
        const char *a = text;
        const char *b = query;
        while (*a && *b && lower_ascii(*a) == lower_ascii(*b)) {
            ++a;
            ++b;
        }
        if (!*b) return 1;
    }
    return 0;
}
static int valid_path(const char *path) {
    if (!path || path[0] != '/' || !path[1]) return 0;
    size_t length = string_length(path);
    if (length >= VFS_MAX_PATH) return 0;
    for (size_t i = 0; i < length; ++i) {
        if ((uint8_t)path[i] < 32 || path[i] == 127) return 0;
        if (path[i] == '.' && i + 1 < length && path[i + 1] == '.') return 0;
    }
    return 1;
}
static void copy_path(char *destination, const char *source) {
    size_t i = 0;
    do {
        destination[i] = source[i];
    } while (source[i++]);
}

void vfs_reset(void) {
    for (size_t i = 0; i < VFS_MAX_FILES; ++i) {
        files[i].path[0] = 0;
        files[i].data = 0;
        files[i].size = 0;
    }
    file_count = 0;
}
int vfs_register(const char *path, const void *data, size_t size) {
    if (!valid_path(path) || file_count >= VFS_MAX_FILES || (!data && size))
        return 0;
    if (vfs_get(path)) return 0;
    vfs_file *file = &files[file_count++];
    copy_path(file->path, path);
    file->data = (const uint8_t *)data;
    file->size = size;
    return 1;
}
const vfs_file *vfs_get(const char *path) {
    if (!path) return 0;
    for (size_t i = 0; i < file_count; ++i)
        if (equal_ci(files[i].path, path)) return &files[i];
    return 0;
}
size_t vfs_count(void) {
    return file_count;
}
const vfs_file *vfs_at(size_t index) {
    return index < file_count ? &files[index] : 0;
}
size_t vfs_index_search(const char *query, vfs_match *matches, size_t capacity) {
    if (!query || !*query) return 0;
    size_t found = 0;
    for (size_t i = 0; i < file_count; ++i) {
        if (!contains_ci(files[i].path, query)) continue;
        if (matches && found < capacity) copy_path(matches[found].path, files[i].path);
        ++found;
    }
    return found;
}
