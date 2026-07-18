#ifndef FS_UTILS_H
#define FS_UTILS_H

#include <stddef.h>
#include <stdint.h>

#include "demo_status.h"

demo_status_t demo_fs_create_directories(const char *path);
int demo_fs_is_date_directory_name(const char *name);
demo_status_t demo_fs_find_oldest_date(const char *root,
                                       const char *excluded_date,
                                       char output[9]);
demo_status_t demo_fs_remove_date_directory(const char *root,
                                            const char *date);
demo_status_t demo_fs_free_bytes(const char *path, uint64_t *free_bytes);
demo_status_t demo_fs_list_date_directories(const char *root,
                                            char (*dates)[9],
                                            size_t capacity,
                                            size_t *count);

#endif
