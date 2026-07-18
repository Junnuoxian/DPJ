#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "test_support.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "fs_io.h"
#include "fs_utils.h"

#ifdef _WIN32
#include <windows.h>

static int is_under_test_root(const wchar_t *path) {
    wchar_t root[32768];
    wchar_t absolute[32768];
    DWORD root_length = GetFullPathNameW(L"test-output",
                                         (DWORD)(sizeof(root) / sizeof(root[0])),
                                         root, NULL);
    DWORD path_length = GetFullPathNameW(path,
                                         (DWORD)(sizeof(absolute) /
                                                 sizeof(absolute[0])),
                                         absolute, NULL);

    if (root_length == 0U || path_length == 0U ||
        root_length >= sizeof(root) / sizeof(root[0]) ||
        path_length >= sizeof(absolute) / sizeof(absolute[0]) ||
        _wcsnicmp(root, absolute, root_length) != 0) {
        return 0;
    }
    return absolute[root_length] == L'\0' ||
           absolute[root_length] == L'\\' || absolute[root_length] == L'/';
}

static int remove_tree_wide(const wchar_t *path) {
    DWORD attributes = GetFileAttributesW(path);

    if (attributes == INVALID_FILE_ATTRIBUTES) {
        DWORD error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND
                   ? 0 : 1;
    }
    if ((attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0U) {
        return (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0U
                   ? (RemoveDirectoryW(path) != 0 ? 0 : 1)
                   : (DeleteFileW(path) != 0 ? 0 : 1);
    }
    if ((attributes & FILE_ATTRIBUTE_DIRECTORY) == 0U) {
        return DeleteFileW(path) != 0 ? 0 : 1;
    }
    {
        wchar_t pattern[32768];
        WIN32_FIND_DATAW entry;
        HANDLE search;
        int length = swprintf(pattern, sizeof(pattern) / sizeof(pattern[0]),
                              L"%ls\\*", path);

        if (length < 0 || (size_t)length >= sizeof(pattern) / sizeof(pattern[0])) {
            return 1;
        }
        search = FindFirstFileW(pattern, &entry);
        if (search == INVALID_HANDLE_VALUE) return 1;
        do {
            wchar_t child[32768];

            if (wcscmp(entry.cFileName, L".") == 0 ||
                wcscmp(entry.cFileName, L"..") == 0) {
                continue;
            }
            length = swprintf(child, sizeof(child) / sizeof(child[0]),
                              L"%ls\\%ls", path, entry.cFileName);
            if (length < 0 ||
                (size_t)length >= sizeof(child) / sizeof(child[0]) ||
                remove_tree_wide(child) != 0) {
                (void)FindClose(search);
                return 1;
            }
        } while (FindNextFileW(search, &entry) != 0);
        if (FindClose(search) == 0) return 1;
    }
    return RemoveDirectoryW(path) != 0 ? 0 : 1;
}

int test_remove_tree(const char *path) {
    wchar_t wide_path[32768];

    if (demo_fs_utf8_to_wide(path, wide_path,
                             sizeof(wide_path) / sizeof(wide_path[0])) !=
            DEMO_STATUS_OK ||
        !is_under_test_root(wide_path)) {
        return 1;
    }
    return remove_tree_wide(wide_path);
}

int test_path_exists(const char *path) {
    wchar_t wide_path[32768];

    return demo_fs_utf8_to_wide(path, wide_path,
                                sizeof(wide_path) / sizeof(wide_path[0])) ==
               DEMO_STATUS_OK &&
           GetFileAttributesW(wide_path) != INVALID_FILE_ATTRIBUTES;
}
#else
#include <dirent.h>
#include <limits.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

static int absolute_lexical(const char *path, char output[PATH_MAX]) {
    char combined[PATH_MAX];
    char *segments[PATH_MAX / 2U];
    size_t segment_count = 0U;
    char *cursor;
    size_t used = 1U;

    if (path == NULL || path[0] == '\0') return 0;
    if (path[0] == '/') {
        if (snprintf(combined, sizeof(combined), "%s", path) < 0) return 0;
    } else {
        char current[PATH_MAX];

        if (getcwd(current, sizeof(current)) == NULL ||
            snprintf(combined, sizeof(combined), "%s/%s", current, path) < 0) {
            return 0;
        }
    }
    cursor = combined;
    while (*cursor != '\0') {
        char *start;

        while (*cursor == '/') cursor++;
        if (*cursor == '\0') break;
        start = cursor;
        while (*cursor != '\0' && *cursor != '/') cursor++;
        if (*cursor != '\0') *cursor++ = '\0';
        if (strcmp(start, ".") == 0) continue;
        if (strcmp(start, "..") == 0) {
            if (segment_count == 0U) return 0;
            segment_count--;
        } else {
            segments[segment_count++] = start;
        }
    }
    output[0] = '/';
    output[1] = '\0';
    for (size_t index = 0U; index < segment_count; ++index) {
        size_t length = strlen(segments[index]);

        if (used + length + 1U >= PATH_MAX) return 0;
        if (used > 1U) output[used++] = '/';
        memcpy(output + used, segments[index], length);
        used += length;
        output[used] = '\0';
    }
    return 1;
}

static int is_under_test_root(const char *path) {
    char root[PATH_MAX];
    char absolute[PATH_MAX];
    size_t length;

    if (!absolute_lexical("test-output", root) ||
        !absolute_lexical(path, absolute)) {
        return 0;
    }
    length = strlen(root);
    return strncmp(root, absolute, length) == 0 &&
           (absolute[length] == '\0' || absolute[length] == '/');
}

static int remove_tree_posix(const char *path) {
    struct stat details;

    if (lstat(path, &details) != 0) return errno == ENOENT ? 0 : 1;
    if (!S_ISDIR(details.st_mode) || S_ISLNK(details.st_mode)) {
        return unlink(path) == 0 ? 0 : 1;
    }
    {
        DIR *directory = opendir(path);
        struct dirent *entry;

        if (directory == NULL) return 1;
        while ((entry = readdir(directory)) != NULL) {
            char child[PATH_MAX];

            if (strcmp(entry->d_name, ".") == 0 ||
                strcmp(entry->d_name, "..") == 0) {
                continue;
            }
            if (snprintf(child, sizeof(child), "%s/%s", path,
                         entry->d_name) < 0 || remove_tree_posix(child) != 0) {
                (void)closedir(directory);
                return 1;
            }
        }
        if (closedir(directory) != 0) return 1;
    }
    return rmdir(path) == 0 ? 0 : 1;
}

int test_remove_tree(const char *path) {
    return is_under_test_root(path) ? remove_tree_posix(path) : 1;
}

int test_path_exists(const char *path) {
    struct stat details;
    return lstat(path, &details) == 0;
}
#endif

int test_make_directory(const char *path) {
    return demo_fs_create_directories(path) == DEMO_STATUS_OK;
}

int test_reset_directory(const char *path) {
    if (test_remove_tree(path) != 0) return 1;
    return test_make_directory(path) ? 0 : 1;
}
