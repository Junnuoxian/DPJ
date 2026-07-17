#include <errno.h>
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

#include "crc32.h"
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
    int write_failed;
    int flush_result;
    int close_result;

    if (file == NULL) {
        return 1;
    }
    write_failed = fwrite(contents, 1U, length, file) != length;
    flush_result = fflush(file);
    close_result = fclose(file);
    return write_failed || flush_result != 0 || close_result != 0;
}

static int read_text(const char *path, char *output, size_t capacity) {
    FILE *file = fopen(path, "rb");
    size_t count;
    int read_error;
    int close_result;

    if (file == NULL || capacity == 0U) {
        if (file != NULL) {
            (void)fclose(file);
        }
        return 1;
    }
    count = fread(output, 1U, capacity - 1U, file);
    read_error = ferror(file);
    close_result = fclose(file);
    if (read_error != 0 || close_result != 0) {
        return 1;
    }
    output[count] = '\0';
    return 0;
}

static int write_cursor_preimage(const char *preimage) {
    char contents[256];
    uint32_t crc32 = demo_crc32(preimage, strlen(preimage));
    int length = snprintf(contents, sizeof(contents),
                          "%scursor_crc32=%08X\n", preimage, crc32);

    if (length < 0 || (size_t)length >= sizeof(contents)) {
        return 1;
    }
    return write_text(TEST_ROOT "/upload.cursor", contents);
}

static int assert_cursor_load_preserves_output(storage_context_t *storage,
                                               demo_status_t expected_status) {
    storage_cursor_t cursor;

    cursor.sequence = 0xA5A5A5A5U;
    cursor.line_crc32 = 0x5A5A5A5AU;
    TEST_ASSERT_EQ_INT(expected_status, storage_load_cursor(storage, &cursor));
    TEST_ASSERT_EQ_INT(0xA5A5A5A5U, cursor.sequence);
    TEST_ASSERT_EQ_INT(0x5A5A5A5AU, cursor.line_crc32);
    return 0;
}

static void make_boundary_root(char *output, size_t target_length) {
    static const char prefix[] = "test-output/storage-boundary";
    size_t length = sizeof(prefix) - 1U;

    memcpy(output, prefix, sizeof(prefix));
    while (length < target_length) {
        size_t offset = length - (sizeof(prefix) - 1U);
        char next = (offset % 20U == 19U && length + 1U < target_length)
                        ? '/' : 'a';

        output[length] = next;
        length++;
    }
    output[length] = '\0';
}

static void make_long_normalizing_root(char output[DEMO_PATH_MAX]) {
    static const char prefix[] = "test-output/storage-normalized";
    static const char segment[] = "/a/..";
    size_t length = sizeof(prefix) - 1U;

    memcpy(output, prefix, sizeof(prefix));
    while (length + sizeof("/20250101/samples.jsonl") <= DEMO_PATH_MAX &&
           length + sizeof(segment) - 1U < DEMO_PATH_MAX) {
        memcpy(output + length, segment, sizeof(segment));
        length += sizeof(segment) - 1U;
    }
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
    char actual[256];
    char expected[256];
    static const char first_preimage[] =
        "sequence=42\nline_crc32=CBF43926\n";
    static const char second_preimage[] =
        "sequence=43\nline_crc32=12345678\n";
    FILE *file;
    int first;

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_open(&storage, TEST_ROOT, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       storage_mark_uploaded(&storage, 42U, 0xCBF43926U));
    TEST_ASSERT_TRUE(path_exists(TEST_ROOT "/upload.cursor"));
    TEST_ASSERT_TRUE(!path_exists(TEST_ROOT "/upload.cursor.tmp"));
    TEST_ASSERT_TRUE(snprintf(expected, sizeof(expected),
                              "%scursor_crc32=%08X\n", first_preimage,
                              demo_crc32(first_preimage,
                                         sizeof(first_preimage) - 1U)) > 0);
    TEST_ASSERT_EQ_INT(0, read_text(TEST_ROOT "/upload.cursor", actual,
                                    sizeof(actual)));
    TEST_ASSERT_EQ_STR(expected, actual);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_load_cursor(&storage, &cursor));
    TEST_ASSERT_EQ_INT(42U, cursor.sequence);
    TEST_ASSERT_EQ_INT(0xCBF43926U, cursor.line_crc32);

    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       storage_mark_uploaded(&storage, 43U, 0x12345678U));
    TEST_ASSERT_TRUE(snprintf(expected, sizeof(expected),
                              "%scursor_crc32=%08X\n", second_preimage,
                              demo_crc32(second_preimage,
                                         sizeof(second_preimage) - 1U)) > 0);
    TEST_ASSERT_EQ_INT(0, read_text(TEST_ROOT "/upload.cursor", actual,
                                    sizeof(actual)));
    TEST_ASSERT_EQ_STR(expected, actual);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_load_cursor(&storage, &cursor));
    TEST_ASSERT_EQ_INT(43U, cursor.sequence);
    TEST_ASSERT_EQ_INT(0x12345678U, cursor.line_crc32);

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

static int test_all_existing_cursor_corruption_returns_crc_error(void) {
    storage_context_t storage;
    char contents[256];
    char *checksum_label;
    char *first_newline;

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_open(&storage, TEST_ROOT, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       storage_mark_uploaded(&storage, 42U, 0xCBF43926U));
    TEST_ASSERT_EQ_INT(0, read_text(TEST_ROOT "/upload.cursor", contents,
                                    sizeof(contents)));
    checksum_label = strstr(contents, "cursor_crc32");
    TEST_ASSERT_TRUE(checksum_label != NULL);
    checksum_label[0] = 'x';
    TEST_ASSERT_EQ_INT(0, write_text(TEST_ROOT "/upload.cursor", contents));
    TEST_ASSERT_EQ_INT(0, assert_cursor_load_preserves_output(
                              &storage, DEMO_STATUS_CRC_ERROR));

    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       storage_mark_uploaded(&storage, 42U, 0xCBF43926U));
    TEST_ASSERT_EQ_INT(0, read_text(TEST_ROOT "/upload.cursor", contents,
                                    sizeof(contents)));
    checksum_label = strstr(contents, "cursor_crc32=");
    TEST_ASSERT_TRUE(checksum_label != NULL);
    checksum_label += strlen("cursor_crc32=");
    checksum_label[0] = checksum_label[0] == '0' ? '1' : '0';
    TEST_ASSERT_EQ_INT(0, write_text(TEST_ROOT "/upload.cursor", contents));
    TEST_ASSERT_EQ_INT(0, assert_cursor_load_preserves_output(
                              &storage, DEMO_STATUS_CRC_ERROR));

    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       storage_mark_uploaded(&storage, 42U, 0xCBF43926U));
    TEST_ASSERT_EQ_INT(0, read_text(TEST_ROOT "/upload.cursor", contents,
                                    sizeof(contents)));
    first_newline = strchr(contents, '\n');
    TEST_ASSERT_TRUE(first_newline != NULL);
    *first_newline = 'x';
    TEST_ASSERT_EQ_INT(0, write_text(TEST_ROOT "/upload.cursor", contents));
    TEST_ASSERT_EQ_INT(0, assert_cursor_load_preserves_output(
                              &storage, DEMO_STATUS_CRC_ERROR));

    TEST_ASSERT_EQ_INT(0, write_text(TEST_ROOT "/upload.cursor", "broken\n"));
    TEST_ASSERT_EQ_INT(0, assert_cursor_load_preserves_output(
                              &storage, DEMO_STATUS_CRC_ERROR));
    TEST_ASSERT_EQ_INT(0, assert_cursor_load_preserves_output(
                              &storage, DEMO_STATUS_CRC_ERROR));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       storage_mark_uploaded(&storage, 7U, 0x01020304U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_load_cursor(&storage,
                                                           &(storage_cursor_t){0}));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_close(&storage));
    TEST_ASSERT_EQ_INT(0, remove(TEST_ROOT "/upload.cursor"));
    return 0;
}

static int test_cursor_numbers_are_exact_and_uint32_bounded(void) {
    storage_context_t storage;

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_open(&storage, TEST_ROOT, 0U));
    TEST_ASSERT_EQ_INT(0, write_cursor_preimage(
                              "sequence=4294967296\nline_crc32=CBF43926\n"));
    TEST_ASSERT_EQ_INT(0, assert_cursor_load_preserves_output(
                              &storage, DEMO_STATUS_FORMAT_ERROR));
    TEST_ASSERT_EQ_INT(0, write_cursor_preimage(
                              "sequence=42\nline_crc32=100000000\n"));
    TEST_ASSERT_EQ_INT(0, assert_cursor_load_preserves_output(
                              &storage, DEMO_STATUS_FORMAT_ERROR));
    TEST_ASSERT_EQ_INT(0, write_cursor_preimage(
                              "sequence=42x\nline_crc32=CBF43926\n"));
    TEST_ASSERT_EQ_INT(0, assert_cursor_load_preserves_output(
                              &storage, DEMO_STATUS_FORMAT_ERROR));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_close(&storage));
    return 0;
}

static int test_storage_root_reserves_longest_required_suffix(void) {
    enum {
        longest_suffix_size = sizeof("/20250101/samples.jsonl")
    };
    storage_context_t storage;
    sensor_sample_t sample = canonical_sample();
    char accepted[DEMO_PATH_MAX];
    char rejected[DEMO_PATH_MAX];
    char samples_path[DEMO_PATH_MAX];
    size_t accepted_length;
    size_t rejected_length;
#ifdef _WIN32
    char current_directory[DEMO_PATH_MAX];
    DWORD current_length = GetCurrentDirectoryA(sizeof(current_directory),
                                                 current_directory);

    TEST_ASSERT_TRUE(current_length > 0U && current_length < sizeof(current_directory));
    TEST_ASSERT_TRUE((size_t)current_length + longest_suffix_size + 2U <
                     DEMO_PATH_MAX);
    accepted_length = DEMO_PATH_MAX - longest_suffix_size -
                      (size_t)current_length - 1U;
#else
    accepted_length = DEMO_PATH_MAX - longest_suffix_size;
#endif
    rejected_length = accepted_length + 1U;

    TEST_ASSERT_EQ_INT(0, reset_root());
    make_boundary_root(accepted, accepted_length);
    make_boundary_root(rejected, rejected_length);
    TEST_ASSERT_EQ_INT(accepted_length, strlen(accepted));
    TEST_ASSERT_EQ_INT(rejected_length, strlen(rejected));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_open(&storage, accepted, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_append(&storage, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_close(&storage));
    TEST_ASSERT_TRUE(snprintf(samples_path, sizeof(samples_path),
                              "%s/20250101/samples.jsonl", accepted) > 0);
    TEST_ASSERT_TRUE(path_exists(samples_path));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_CAPACITY_ERROR,
                       storage_open(&storage, rejected, 0U));
    return 0;
}

static int test_long_lexical_root_is_rejected_before_normalization(void) {
    storage_context_t storage;
    char root[DEMO_PATH_MAX];

    TEST_ASSERT_EQ_INT(0, reset_root());
    make_long_normalizing_root(root);
    TEST_ASSERT_TRUE(strlen(root) < DEMO_PATH_MAX);
    TEST_ASSERT_TRUE(strlen(root) + sizeof("/20250101/samples.jsonl") >
                     DEMO_PATH_MAX);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_CAPACITY_ERROR,
                       storage_open(&storage, root, 0U));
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
    TEST_RUN(test_storage_root_reserves_longest_required_suffix);
    TEST_RUN(test_long_lexical_root_is_rejected_before_normalization);
    TEST_RUN(test_cursor_numbers_are_exact_and_uint32_bounded);
    TEST_RUN(test_all_existing_cursor_corruption_returns_crc_error);
    TEST_RUN(test_unwritable_root_returns_nonfatal_io_error);
    TEST_RUN(test_storage_rolls_over_at_next_utc_date);
    TEST_RUN(test_oldest_date_and_cleanup_accept_safe_directories_only);
    return 0;
}
