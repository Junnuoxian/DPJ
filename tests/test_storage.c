#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "demo_status.h"
#include "sensor_sample.h"
#include "../modules/storage/storage.h"
#include "sample_json.h"
#include "test_harness.h"

#define TEST_ROOT "test-output/storage"

static int path_exists(const char *path) {
#ifdef _WIN32
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
#else
    struct stat details;
    return stat(path, &details) == 0;
#endif
}

static int make_directory(const char *path) {
#ifdef _WIN32
    return CreateDirectoryA(path, NULL) != 0 || GetLastError() == ERROR_ALREADY_EXISTS;
#else
    return mkdir(path, 0777) == 0 || errno == EEXIST;
#endif
}

static int remove_tree(const char *path) {
#ifdef _WIN32
    WIN32_FIND_DATAA entry;
    HANDLE search;
    char pattern[512];
    char child[512];
    DWORD attributes = GetFileAttributesA(path);

    if (attributes == INVALID_FILE_ATTRIBUTES) {
        return 0;
    }
    if ((attributes & FILE_ATTRIBUTE_DIRECTORY) == 0U) {
        return DeleteFileA(path) != 0 ? 0 : 1;
    }
    if (snprintf(pattern, sizeof(pattern), "%s/*", path) < 0) {
        return 1;
    }
    search = FindFirstFileA(pattern, &entry);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (strcmp(entry.cFileName, ".") == 0 ||
                strcmp(entry.cFileName, "..") == 0) {
                continue;
            }
            if (snprintf(child, sizeof(child), "%s/%s", path,
                         entry.cFileName) < 0 || remove_tree(child) != 0) {
                (void)FindClose(search);
                return 1;
            }
        } while (FindNextFileA(search, &entry) != 0);
        (void)FindClose(search);
    }
    return RemoveDirectoryA(path) != 0 ? 0 : 1;
#else
    (void)path;
    return 1;
#endif
}

static int reset_root(void) {
    if (remove_tree("test-output") != 0) {
        return 1;
    }
    return make_directory("test-output") ? 0 : 1;
}

static int write_text(const char *path, const char *contents) {
    FILE *file = fopen(path, "wb");
    size_t length = strlen(contents);

    if (file == NULL) {
        return 1;
    }
    if (fwrite(contents, 1U, length, file) != length ||
        fflush(file) != 0 || fclose(file) != 0) {
        return 1;
    }
    return 0;
}

static int read_text(const char *path, char *output, size_t capacity) {
    FILE *file = fopen(path, "rb");
    size_t count;

    if (file == NULL || capacity == 0U) {
        if (file != NULL) {
            (void)fclose(file);
        }
        return 1;
    }
    count = fread(output, 1U, capacity - 1U, file);
    if (ferror(file) != 0 || fclose(file) != 0) {
        return 1;
    }
    output[count] = '\0';
    return 0;
}

static sensor_sample_t canonical_sample(void) {
    sensor_sample_t sample = {0};

    sample.timestamp_ms = 1735689600000LL;
    sample.sequence = 42U;
    sample.valid_channels = SENSOR_ALL_CHANNELS_MASK;
    sample.values[0] = 123;
    sample.values[1] = -456;
    sample.values[2] = 32767;
    sample.values[3] = -32768;
    sample.values[4] = 0;
    sample.values[5] = 42;
    sample.quality = 0U;
    return sample;
}

static int test_sample_json_is_canonical_and_bounded(void) {
    static const char expected[] =
        "{\"timestamp\":1735689600000,\"sequence\":42,\"validChannels\":63,"
        "\"values\":[123,-456,32767,-32768,0,42],\"quality\":0}";
    sensor_sample_t sample = canonical_sample();
    char output[256];
    size_t written = 999U;

    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       sample_json_encode(&sample, output, sizeof(output), &written));
    TEST_ASSERT_EQ_STR(expected, output);
    TEST_ASSERT_EQ_INT(strlen(expected), written);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_CAPACITY_ERROR,
                       sample_json_encode(&sample, output, strlen(expected), &written));
    TEST_ASSERT_EQ_INT(0U, written);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       sample_json_encode(NULL, output, sizeof(output), &written));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       sample_json_encode(&sample, NULL, sizeof(output), &written));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       sample_json_encode(&sample, output, sizeof(output), NULL));
    return 0;
}

static int test_storage_creates_jsonl_and_appends_after_reopen(void) {
    static const char expected_line[] =
        "{\"timestamp\":1735689600000,\"sequence\":42,\"validChannels\":63,"
        "\"values\":[123,-456,32767,-32768,0,42],\"quality\":0}\n";
    storage_context_t storage;
    sensor_sample_t sample = canonical_sample();
    char actual[512];
    char expected[512];

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_open(&storage, TEST_ROOT, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_append(&storage, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_close(&storage));
    TEST_ASSERT_TRUE(path_exists(TEST_ROOT "/20250101/samples.jsonl"));
    TEST_ASSERT_EQ_INT(0, read_text(TEST_ROOT "/20250101/samples.jsonl",
                                    actual, sizeof(actual)));
    TEST_ASSERT_EQ_STR(expected_line, actual);

    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_open(&storage, TEST_ROOT, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_append(&storage, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_close(&storage));
    TEST_ASSERT_TRUE(snprintf(expected, sizeof(expected), "%s%s", expected_line,
                              expected_line) > 0);
    TEST_ASSERT_EQ_INT(0, read_text(TEST_ROOT "/20250101/samples.jsonl",
                                    actual, sizeof(actual)));
    TEST_ASSERT_EQ_STR(expected, actual);
    return 0;
}

static int test_cursor_round_trip_is_atomic_and_crc_checked(void) {
    storage_context_t storage;
    storage_cursor_t cursor = {0};
    FILE *file;
    int first;

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_open(&storage, TEST_ROOT, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       storage_mark_uploaded(&storage, 42U, 0xCBF43926U));
    TEST_ASSERT_TRUE(path_exists(TEST_ROOT "/upload.cursor"));
    TEST_ASSERT_TRUE(!path_exists(TEST_ROOT "/upload.cursor.tmp"));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_load_cursor(&storage, &cursor));
    TEST_ASSERT_EQ_INT(42U, cursor.sequence);
    TEST_ASSERT_EQ_INT(0xCBF43926U, cursor.line_crc32);

    file = fopen(TEST_ROOT "/upload.cursor", "r+b");
    TEST_ASSERT_TRUE(file != NULL);
    first = fgetc(file);
    TEST_ASSERT_TRUE(first != EOF);
    TEST_ASSERT_EQ_INT(0, fseek(file, 0L, SEEK_SET));
    TEST_ASSERT_TRUE(fputc(first == 's' ? 'x' : 's', file) != EOF);
    TEST_ASSERT_EQ_INT(0, fflush(file));
    TEST_ASSERT_EQ_INT(0, fclose(file));
    cursor.sequence = 99U;
    cursor.line_crc32 = 88U;
    TEST_ASSERT_EQ_INT(DEMO_STATUS_CRC_ERROR,
                       storage_load_cursor(&storage, &cursor));
    TEST_ASSERT_EQ_INT(99U, cursor.sequence);
    TEST_ASSERT_EQ_INT(88U, cursor.line_crc32);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_close(&storage));
    return 0;
}

static int test_storage_rolls_over_at_next_utc_date(void) {
    storage_context_t storage;
    sensor_sample_t sample = canonical_sample();

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_open(&storage, TEST_ROOT, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_append(&storage, &sample));
    sample.timestamp_ms = 1735776000000LL;
    sample.sequence = 43U;
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_append(&storage, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_close(&storage));
    TEST_ASSERT_TRUE(path_exists(TEST_ROOT "/20250101/samples.jsonl"));
    TEST_ASSERT_TRUE(path_exists(TEST_ROOT "/20250102/samples.jsonl"));
    return 0;
}

static int test_oldest_date_and_cleanup_accept_safe_directories_only(void) {
    storage_context_t storage;
    sensor_sample_t sample = canonical_sample();
    char oldest[9];

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_TRUE(make_directory(TEST_ROOT));
    TEST_ASSERT_TRUE(make_directory(TEST_ROOT "/20240101"));
    TEST_ASSERT_TRUE(make_directory(TEST_ROOT "/20231231"));
    TEST_ASSERT_TRUE(make_directory(TEST_ROOT "/20240230"));
    TEST_ASSERT_TRUE(make_directory(TEST_ROOT "/2024010x"));
    TEST_ASSERT_TRUE(make_directory(TEST_ROOT "/123456789"));
    TEST_ASSERT_EQ_INT(0, write_text(TEST_ROOT "/20220101", "not a directory"));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_open(&storage, TEST_ROOT, UINT64_MAX));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_append(&storage, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       storage_find_oldest_date(&storage, oldest));
    TEST_ASSERT_EQ_STR("20231231", oldest);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_CAPACITY_ERROR,
                       storage_enforce_space(&storage));
    TEST_ASSERT_TRUE(!path_exists(TEST_ROOT "/20231231"));
    TEST_ASSERT_TRUE(!path_exists(TEST_ROOT "/20240101"));
    TEST_ASSERT_TRUE(path_exists(TEST_ROOT "/20250101"));
    TEST_ASSERT_TRUE(path_exists(TEST_ROOT "/20240230"));
    TEST_ASSERT_TRUE(path_exists(TEST_ROOT "/2024010x"));
    TEST_ASSERT_TRUE(path_exists(TEST_ROOT "/123456789"));
    TEST_ASSERT_TRUE(path_exists(TEST_ROOT "/20220101"));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_close(&storage));
    return 0;
}

static int test_unwritable_root_returns_nonfatal_io_error(void) {
    storage_context_t storage;

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_EQ_INT(0, write_text("test-output/storage-blocker", "file"));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_IO_ERROR,
                       storage_open(&storage,
                                    "test-output/storage-blocker/child", 0U));
    TEST_ASSERT_EQ_INT(0, remove("test-output/storage-blocker"));
    return 0;
}

int main(void) {
    TEST_RUN(test_sample_json_is_canonical_and_bounded);
    TEST_RUN(test_storage_creates_jsonl_and_appends_after_reopen);
    TEST_RUN(test_cursor_round_trip_is_atomic_and_crc_checked);
    TEST_RUN(test_unwritable_root_returns_nonfatal_io_error);
    TEST_RUN(test_storage_rolls_over_at_next_utc_date);
    TEST_RUN(test_oldest_date_and_cleanup_accept_safe_directories_only);
    return 0;
}
