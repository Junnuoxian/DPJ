#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "fs_io.h"

#include <limits.h>
#include <stdio.h>

#ifdef _WIN32
#include <windows.h>
#include <io.h>

demo_status_t demo_fs_utf8_to_wide(const char *input, wchar_t *output,
                                   size_t capacity) {
    int required;

    if (input == NULL || output == NULL || capacity == 0U ||
        capacity > (size_t)INT_MAX) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    required = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, input, -1,
                                   output, (int)capacity);
    if (required == 0) {
        return GetLastError() == ERROR_INSUFFICIENT_BUFFER
                   ? DEMO_STATUS_CAPACITY_ERROR : DEMO_STATUS_FORMAT_ERROR;
    }
    return DEMO_STATUS_OK;
}

demo_status_t demo_fs_wide_to_utf8(const wchar_t *input, char *output,
                                   size_t capacity) {
    int required;

    if (input == NULL || output == NULL || capacity == 0U ||
        capacity > (size_t)INT_MAX) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    required = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, input, -1,
                                   output, (int)capacity, NULL, NULL);
    if (required == 0) {
        return GetLastError() == ERROR_INSUFFICIENT_BUFFER
                   ? DEMO_STATUS_CAPACITY_ERROR : DEMO_STATUS_FORMAT_ERROR;
    }
    return DEMO_STATUS_OK;
}

FILE *demo_fs_fopen_utf8(const char *path, const char *mode) {
    wchar_t wide_path[32768];
    wchar_t wide_mode[16];

    if (demo_fs_utf8_to_wide(path, wide_path,
                             sizeof(wide_path) / sizeof(wide_path[0])) !=
            DEMO_STATUS_OK ||
        demo_fs_utf8_to_wide(mode, wide_mode,
                             sizeof(wide_mode) / sizeof(wide_mode[0])) !=
            DEMO_STATUS_OK) {
        return NULL;
    }
    return _wfopen(wide_path, wide_mode);
}

demo_status_t demo_fs_remove_file_utf8(const char *path) {
    wchar_t wide_path[32768];

    if (demo_fs_utf8_to_wide(path, wide_path,
                             sizeof(wide_path) / sizeof(wide_path[0])) !=
        DEMO_STATUS_OK) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    return DeleteFileW(wide_path) != 0 ? DEMO_STATUS_OK
                                       : DEMO_STATUS_IO_ERROR;
}

demo_status_t demo_fs_replace_file_utf8(const char *temporary,
                                        const char *final_path) {
    wchar_t wide_temporary[32768];
    wchar_t wide_final[32768];

    if (demo_fs_utf8_to_wide(temporary, wide_temporary,
                             sizeof(wide_temporary) /
                                 sizeof(wide_temporary[0])) != DEMO_STATUS_OK ||
        demo_fs_utf8_to_wide(final_path, wide_final,
                             sizeof(wide_final) / sizeof(wide_final[0])) !=
            DEMO_STATUS_OK) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    return MoveFileExW(wide_temporary, wide_final,
                       MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0
               ? DEMO_STATUS_OK : DEMO_STATUS_IO_ERROR;
}

int demo_fs_path_exists_utf8(const char *path) {
    wchar_t wide_path[32768];

    return demo_fs_utf8_to_wide(path, wide_path,
                                sizeof(wide_path) / sizeof(wide_path[0])) ==
               DEMO_STATUS_OK &&
           GetFileAttributesW(wide_path) != INVALID_FILE_ATTRIBUTES;
}

demo_status_t demo_fs_truncate_open_file(FILE *file, uint64_t size) {
    if (file == NULL || size > INT64_MAX) return DEMO_STATUS_INVALID_ARGUMENT;
    return _chsize_s(_fileno(file), (__int64)size) == 0
               ? DEMO_STATUS_OK : DEMO_STATUS_IO_ERROR;
}

demo_status_t demo_fs_flush_durable(FILE *file) {
    if (file == NULL) return DEMO_STATUS_INVALID_ARGUMENT;
    return fflush(file) == 0 && _commit(_fileno(file)) == 0
               ? DEMO_STATUS_OK : DEMO_STATUS_IO_ERROR;
}
#else
#include <sys/stat.h>
#include <unistd.h>
FILE *demo_fs_fopen_utf8(const char *path, const char *mode) {
    if (path == NULL || mode == NULL) return NULL;
    return fopen(path, mode);
}

demo_status_t demo_fs_remove_file_utf8(const char *path) {
    if (path == NULL) return DEMO_STATUS_INVALID_ARGUMENT;
    return remove(path) == 0 ? DEMO_STATUS_OK : DEMO_STATUS_IO_ERROR;
}

demo_status_t demo_fs_replace_file_utf8(const char *temporary,
                                        const char *final_path) {
    if (temporary == NULL || final_path == NULL) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    return rename(temporary, final_path) == 0 ? DEMO_STATUS_OK
                                              : DEMO_STATUS_IO_ERROR;
}

int demo_fs_path_exists_utf8(const char *path) {
    struct stat details;
    return path != NULL && lstat(path, &details) == 0;
}

demo_status_t demo_fs_truncate_open_file(FILE *file, uint64_t size) {
    if (file == NULL || size > (uint64_t)INT64_MAX) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    return ftruncate(fileno(file), (off_t)size) == 0
               ? DEMO_STATUS_OK : DEMO_STATUS_IO_ERROR;
}

demo_status_t demo_fs_flush_durable(FILE *file) {
    if (file == NULL) return DEMO_STATUS_INVALID_ARGUMENT;
    return fflush(file) == 0 && fsync(fileno(file)) == 0
               ? DEMO_STATUS_OK : DEMO_STATUS_IO_ERROR;
}
#endif
