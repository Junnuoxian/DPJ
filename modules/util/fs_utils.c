#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "fs_utils.h"

#include <stdio.h>
#include <string.h>

#include "app_config.h"
#include "fs_io.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#endif

#define FS_DERIVED_PATH_MAX (DEMO_PATH_MAX + 32U)

static int is_separator(char value) {
    return value == '/' || value == '\\';
}

static demo_status_t create_one_directory(const char *path) {
#ifdef _WIN32
    wchar_t wide_path[32768];
    DWORD attributes;

    if (demo_fs_utf8_to_wide(path, wide_path,
                             sizeof(wide_path) / sizeof(wide_path[0])) !=
        DEMO_STATUS_OK) {
        return DEMO_STATUS_FORMAT_ERROR;
    }
    attributes = GetFileAttributesW(wide_path);

    if (attributes != INVALID_FILE_ATTRIBUTES) {
        return (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0U
                   ? DEMO_STATUS_OK : DEMO_STATUS_IO_ERROR;
    }
    if (CreateDirectoryW(wide_path, NULL) != 0) {
        return DEMO_STATUS_OK;
    }
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        attributes = GetFileAttributesW(wide_path);
        return attributes != INVALID_FILE_ATTRIBUTES &&
                       (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0U
                   ? DEMO_STATUS_OK : DEMO_STATUS_IO_ERROR;
    }
    return DEMO_STATUS_IO_ERROR;
#else
    struct stat details;

    if (stat(path, &details) == 0) {
        return S_ISDIR(details.st_mode) ? DEMO_STATUS_OK : DEMO_STATUS_IO_ERROR;
    }
    if (mkdir(path, 0777) == 0) {
        return DEMO_STATUS_OK;
    }
    return errno == EEXIST ? DEMO_STATUS_OK : DEMO_STATUS_IO_ERROR;
#endif
}

demo_status_t demo_fs_create_directories(const char *path) {
    char copy[DEMO_PATH_MAX];
    size_t length;

    if (path == NULL || path[0] == '\0') {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    length = strlen(path);
    if (length >= sizeof(copy)) {
        return DEMO_STATUS_CAPACITY_ERROR;
    }
    memcpy(copy, path, length + 1U);

    for (size_t index = 0U; index < length; ++index) {
        demo_status_t status;

        if (!is_separator(copy[index])) {
            continue;
        }
        if (index == 0U || (index == 2U && copy[1] == ':') ||
            is_separator(copy[index - 1U])) {
            continue;
        }
        copy[index] = '\0';
        status = create_one_directory(copy);
        copy[index] = path[index];
        if (status != DEMO_STATUS_OK) {
            return status;
        }
    }
    if (is_separator(copy[length - 1U])) {
        copy[length - 1U] = '\0';
    }
    return copy[0] == '\0' ? DEMO_STATUS_OK : create_one_directory(copy);
}

static int is_leap_year(unsigned int year) {
    return (year % 4U == 0U && year % 100U != 0U) || year % 400U == 0U;
}

int demo_fs_is_date_directory_name(const char *name) {
    static const unsigned int days_per_month[] = {
        31U, 28U, 31U, 30U, 31U, 30U, 31U, 31U, 30U, 31U, 30U, 31U
    };
    unsigned int year = 0U;
    unsigned int month = 0U;
    unsigned int day = 0U;
    unsigned int max_day;

    if (name == NULL || strlen(name) != 8U) {
        return 0;
    }
    for (size_t index = 0U; index < 8U; ++index) {
        if (name[index] < '0' || name[index] > '9') {
            return 0;
        }
    }
    for (size_t index = 0U; index < 4U; ++index) {
        year = year * 10U + (unsigned int)(name[index] - '0');
    }
    month = (unsigned int)(name[4] - '0') * 10U +
            (unsigned int)(name[5] - '0');
    day = (unsigned int)(name[6] - '0') * 10U +
          (unsigned int)(name[7] - '0');
    if (year == 0U || month == 0U || month > 12U) {
        return 0;
    }
    max_day = days_per_month[month - 1U];
    if (month == 2U && is_leap_year(year)) {
        max_day = 29U;
    }
    return day > 0U && day <= max_day;
}

static demo_status_t build_child_path(const char *root, const char *name,
                                      char *output, size_t capacity) {
    int result;

    if (root == NULL || root[0] == '\0' || name == NULL || output == NULL ||
        capacity == 0U) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    result = snprintf(output, capacity, "%s/%s", root, name);
    if (result < 0) {
        return DEMO_STATUS_FORMAT_ERROR;
    }
    return (size_t)result >= capacity
               ? DEMO_STATUS_CAPACITY_ERROR : DEMO_STATUS_OK;
}

demo_status_t demo_fs_find_oldest_date(const char *root,
                                       const char *excluded_date,
                                       char output[9]) {
    char oldest[9] = {0};

    if (root == NULL || root[0] == '\0' || output == NULL) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
#ifdef _WIN32
    WIN32_FIND_DATAW entry;
    HANDLE search;
    char pattern[FS_DERIVED_PATH_MAX];
    wchar_t wide_pattern[32768];
    demo_status_t status = build_child_path(root, "*", pattern,
                                            sizeof(pattern));

    if (status != DEMO_STATUS_OK) {
        return status;
    }
    status = demo_fs_utf8_to_wide(pattern, wide_pattern,
                                  sizeof(wide_pattern) /
                                      sizeof(wide_pattern[0]));
    if (status != DEMO_STATUS_OK) return status;
    search = FindFirstFileW(wide_pattern, &entry);
    if (search == INVALID_HANDLE_VALUE) {
        return DEMO_STATUS_IO_ERROR;
    }
    do {
        char name[DEMO_PATH_MAX];

        if (demo_fs_wide_to_utf8(entry.cFileName, name, sizeof(name)) !=
            DEMO_STATUS_OK) {
            (void)FindClose(search);
            return DEMO_STATUS_FORMAT_ERROR;
        }
        if ((entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0U ||
            (entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0U ||
            !demo_fs_is_date_directory_name(name) ||
            (excluded_date != NULL &&
             strcmp(name, excluded_date) == 0)) {
            continue;
        }
        if (oldest[0] == '\0' || strcmp(name, oldest) < 0) {
            memcpy(oldest, name, sizeof(oldest));
        }
    } while (FindNextFileW(search, &entry) != 0);
    (void)FindClose(search);
#else
    DIR *directory = opendir(root);
    struct dirent *entry;

    if (directory == NULL) {
        return DEMO_STATUS_IO_ERROR;
    }
    while ((entry = readdir(directory)) != NULL) {
        char child[FS_DERIVED_PATH_MAX];
        struct stat details;

        if (!demo_fs_is_date_directory_name(entry->d_name) ||
            (excluded_date != NULL && strcmp(entry->d_name, excluded_date) == 0) ||
            build_child_path(root, entry->d_name, child, sizeof(child)) !=
                DEMO_STATUS_OK || lstat(child, &details) != 0 ||
            !S_ISDIR(details.st_mode)) {
            continue;
        }
        if (oldest[0] == '\0' || strcmp(entry->d_name, oldest) < 0) {
            memcpy(oldest, entry->d_name, sizeof(oldest));
        }
    }
    (void)closedir(directory);
#endif
    if (oldest[0] == '\0') {
        return DEMO_STATUS_DISABLED;
    }
    memcpy(output, oldest, sizeof(oldest));
    return DEMO_STATUS_OK;
}

#ifdef _WIN32
static demo_status_t remove_tree_windows(const char *path) {
    wchar_t wide_path[32768];
    DWORD attributes;

    if (demo_fs_utf8_to_wide(path, wide_path,
                             sizeof(wide_path) / sizeof(wide_path[0])) !=
        DEMO_STATUS_OK) {
        return DEMO_STATUS_FORMAT_ERROR;
    }
    attributes = GetFileAttributesW(wide_path);

    if (attributes == INVALID_FILE_ATTRIBUTES) {
        return DEMO_STATUS_IO_ERROR;
    }
    if ((attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0U) {
        return (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0U
                   ? (RemoveDirectoryW(wide_path) != 0 ? DEMO_STATUS_OK
                                                  : DEMO_STATUS_IO_ERROR)
                   : (DeleteFileW(wide_path) != 0 ? DEMO_STATUS_OK
                                             : DEMO_STATUS_IO_ERROR);
    }
    if ((attributes & FILE_ATTRIBUTE_DIRECTORY) == 0U) {
        return DeleteFileW(wide_path) != 0 ? DEMO_STATUS_OK
                                           : DEMO_STATUS_IO_ERROR;
    }

    {
        WIN32_FIND_DATAW entry;
        HANDLE search;
        char pattern[FS_DERIVED_PATH_MAX];
        wchar_t wide_pattern[32768];
        demo_status_t status = build_child_path(path, "*", pattern,
                                                sizeof(pattern));

        if (status != DEMO_STATUS_OK) {
            return status;
        }
        status = demo_fs_utf8_to_wide(pattern, wide_pattern,
                                      sizeof(wide_pattern) /
                                          sizeof(wide_pattern[0]));
        if (status != DEMO_STATUS_OK) return status;
        search = FindFirstFileW(wide_pattern, &entry);
        if (search == INVALID_HANDLE_VALUE) {
            return DEMO_STATUS_IO_ERROR;
        }
        do {
            char child[FS_DERIVED_PATH_MAX];
            char name[DEMO_PATH_MAX];

            if (wcscmp(entry.cFileName, L".") == 0 ||
                wcscmp(entry.cFileName, L"..") == 0) {
                continue;
            }
            status = demo_fs_wide_to_utf8(entry.cFileName, name,
                                          sizeof(name));
            if (status == DEMO_STATUS_OK) {
                status = build_child_path(path, name, child,
                                      sizeof(child));
            }
            if (status == DEMO_STATUS_OK) {
                status = remove_tree_windows(child);
            }
            if (status != DEMO_STATUS_OK) {
                (void)FindClose(search);
                return status;
            }
        } while (FindNextFileW(search, &entry) != 0);
        (void)FindClose(search);
    }
    return RemoveDirectoryW(wide_path) != 0 ? DEMO_STATUS_OK
                                            : DEMO_STATUS_IO_ERROR;
}
#else
static demo_status_t remove_tree_posix(const char *path) {
    struct stat details;

    if (lstat(path, &details) != 0) {
        return DEMO_STATUS_IO_ERROR;
    }
    if (!S_ISDIR(details.st_mode) || S_ISLNK(details.st_mode)) {
        return unlink(path) == 0 ? DEMO_STATUS_OK : DEMO_STATUS_IO_ERROR;
    }
    {
        DIR *directory = opendir(path);
        struct dirent *entry;

        if (directory == NULL) {
            return DEMO_STATUS_IO_ERROR;
        }
        while ((entry = readdir(directory)) != NULL) {
            char child[FS_DERIVED_PATH_MAX];
            demo_status_t status;

            if (strcmp(entry->d_name, ".") == 0 ||
                strcmp(entry->d_name, "..") == 0) {
                continue;
            }
            status = build_child_path(path, entry->d_name, child,
                                      sizeof(child));
            if (status == DEMO_STATUS_OK) {
                status = remove_tree_posix(child);
            }
            if (status != DEMO_STATUS_OK) {
                (void)closedir(directory);
                return status;
            }
        }
        (void)closedir(directory);
    }
    return rmdir(path) == 0 ? DEMO_STATUS_OK : DEMO_STATUS_IO_ERROR;
}
#endif

demo_status_t demo_fs_remove_date_directory(const char *root,
                                            const char *date) {
    char path[FS_DERIVED_PATH_MAX];
    demo_status_t status;

    if (root == NULL || root[0] == '\0' ||
        !demo_fs_is_date_directory_name(date)) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    status = build_child_path(root, date, path, sizeof(path));
    if (status != DEMO_STATUS_OK) {
        return status;
    }
#ifdef _WIN32
    return remove_tree_windows(path);
#else
    return remove_tree_posix(path);
#endif
}

demo_status_t demo_fs_free_bytes(const char *path, uint64_t *free_bytes) {
    if (path == NULL || path[0] == '\0' || free_bytes == NULL) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
#ifdef _WIN32
    ULARGE_INTEGER available;
    wchar_t wide_path[32768];

    if (demo_fs_utf8_to_wide(path, wide_path,
                             sizeof(wide_path) / sizeof(wide_path[0])) !=
            DEMO_STATUS_OK ||
        GetDiskFreeSpaceExW(wide_path, &available, NULL, NULL) == 0) {
        return DEMO_STATUS_IO_ERROR;
    }
    *free_bytes = (uint64_t)available.QuadPart;
#else
    struct statvfs details;

    if (statvfs(path, &details) != 0) {
        return DEMO_STATUS_IO_ERROR;
    }
    *free_bytes = (uint64_t)details.f_bavail * (uint64_t)details.f_frsize;
#endif
    return DEMO_STATUS_OK;
}

static demo_status_t insert_date_sorted(char (*dates)[9], size_t capacity,
                                        size_t *count, const char *date) {
    size_t position;

    if (*count >= capacity) return DEMO_STATUS_CAPACITY_ERROR;
    position = *count;
    while (position > 0U && strcmp(dates[position - 1U], date) > 0) {
        memcpy(dates[position], dates[position - 1U], 9U);
        position--;
    }
    memcpy(dates[position], date, 9U);
    (*count)++;
    return DEMO_STATUS_OK;
}

demo_status_t demo_fs_list_date_directories(const char *root,
                                            char (*dates)[9],
                                            size_t capacity,
                                            size_t *count) {
    size_t found = 0U;

    if (root == NULL || root[0] == '\0' || dates == NULL ||
        capacity == 0U || count == NULL) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
#ifdef _WIN32
    {
        char pattern[FS_DERIVED_PATH_MAX];
        wchar_t wide_pattern[32768];
        WIN32_FIND_DATAW entry;
        HANDLE search;
        demo_status_t status = build_child_path(root, "*", pattern,
                                                sizeof(pattern));

        if (status != DEMO_STATUS_OK) return status;
        status = demo_fs_utf8_to_wide(pattern, wide_pattern,
                                      sizeof(wide_pattern) /
                                          sizeof(wide_pattern[0]));
        if (status != DEMO_STATUS_OK) return status;
        search = FindFirstFileW(wide_pattern, &entry);
        if (search == INVALID_HANDLE_VALUE) return DEMO_STATUS_IO_ERROR;
        do {
            char name[DEMO_PATH_MAX];

            if ((entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0U ||
                (entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0U) {
                continue;
            }
            status = demo_fs_wide_to_utf8(entry.cFileName, name, sizeof(name));
            if (status != DEMO_STATUS_OK) {
                (void)FindClose(search);
                return status;
            }
            if (!demo_fs_is_date_directory_name(name)) continue;
            status = insert_date_sorted(dates, capacity, &found, name);
            if (status != DEMO_STATUS_OK) {
                (void)FindClose(search);
                return status;
            }
        } while (FindNextFileW(search, &entry) != 0);
        if (FindClose(search) == 0) return DEMO_STATUS_IO_ERROR;
    }
#else
    {
        DIR *directory = opendir(root);
        struct dirent *entry;

        if (directory == NULL) return DEMO_STATUS_IO_ERROR;
        while ((entry = readdir(directory)) != NULL) {
            char child[FS_DERIVED_PATH_MAX];
            struct stat details;
            demo_status_t status;

            if (!demo_fs_is_date_directory_name(entry->d_name) ||
                build_child_path(root, entry->d_name, child, sizeof(child)) !=
                    DEMO_STATUS_OK ||
                lstat(child, &details) != 0 || !S_ISDIR(details.st_mode) ||
                S_ISLNK(details.st_mode)) {
                continue;
            }
            status = insert_date_sorted(dates, capacity, &found,
                                        entry->d_name);
            if (status != DEMO_STATUS_OK) {
                (void)closedir(directory);
                return status;
            }
        }
        if (closedir(directory) != 0) return DEMO_STATUS_IO_ERROR;
    }
#endif
    *count = found;
    return DEMO_STATUS_OK;
}
