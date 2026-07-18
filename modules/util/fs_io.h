#ifndef DEMO_FS_IO_H
#define DEMO_FS_IO_H

#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#ifdef _WIN32
#include <wchar.h>
#endif

#include "demo_status.h"

FILE *demo_fs_fopen_utf8(const char *path, const char *mode);
demo_status_t demo_fs_remove_file_utf8(const char *path);
demo_status_t demo_fs_replace_file_utf8(const char *temporary,
                                        const char *final_path);
int demo_fs_path_exists_utf8(const char *path);
demo_status_t demo_fs_truncate_open_file(FILE *file, uint64_t size);
demo_status_t demo_fs_flush_durable(FILE *file);
#ifdef _WIN32
demo_status_t demo_fs_utf8_to_wide(const char *input, wchar_t *output,
                                   size_t capacity);
demo_status_t demo_fs_wide_to_utf8(const wchar_t *input, char *output,
                                   size_t capacity);
#endif

#endif
