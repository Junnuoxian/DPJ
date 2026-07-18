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

#include "demo_status.h"
#include "fs_io.h"
#include "sensor_sample.h"
#include "../modules/storage/storage.h"
#include "sample_json.h"
#include "test_harness.h"
#include "test_support.h"

#define TEST_ROOT "test-output/storage"

static int reset_root(void) {
    if (test_reset_directory("test-output") != 0) return 1;
    return test_make_directory(TEST_ROOT) ? 0 : 1;
}

static int write_text(const char *path, const char *contents) {
    FILE *file = demo_fs_fopen_utf8(path, "wb");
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
    FILE *file = demo_fs_fopen_utf8(path, "rb");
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
    TEST_ASSERT_EQ_INT(
        DEMO_STATUS_FORMAT_ERROR,
        sample_json_decode(
            "{\"timestamp\":01735689600000,\"sequence\":42,\"validChannels\":63,"
            "\"values\":[123,-456,32767,-32768,0,42],\"quality\":0}",
            strlen("{\"timestamp\":01735689600000,\"sequence\":42,"
                   "\"validChannels\":63,\"values\":[123,-456,32767,-32768,0,42],"
                   "\"quality\":0}"),
            &sample));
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
    TEST_ASSERT_TRUE(test_path_exists(TEST_ROOT "/20250101/samples.jsonl"));
    TEST_ASSERT_EQ_INT(0, read_text(TEST_ROOT "/20250101/samples.jsonl",
                                    actual, sizeof(actual)));
    TEST_ASSERT_EQ_STR(expected_line, actual);

    sample.sequence = 43U;
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_open(&storage, TEST_ROOT, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_append(&storage, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_close(&storage));
    TEST_ASSERT_TRUE(snprintf(expected, sizeof(expected), "%s%s", expected_line,
                              "{\"timestamp\":1735689600000,\"sequence\":43,"
                              "\"validChannels\":63,\"values\":[123,-456,32767,"
                              "-32768,0,42],\"quality\":0}\n") > 0);
    TEST_ASSERT_EQ_INT(0, read_text(TEST_ROOT "/20250101/samples.jsonl",
                                    actual, sizeof(actual)));
    TEST_ASSERT_EQ_STR(expected, actual);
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
    wchar_t current_directory[DEMO_PATH_MAX];
    DWORD current_length = GetCurrentDirectoryW(
        (DWORD)(sizeof(current_directory) / sizeof(current_directory[0])),
        current_directory);

    TEST_ASSERT_TRUE(current_length > 0U &&
                     current_length < sizeof(current_directory) /
                                          sizeof(current_directory[0]));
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
    TEST_ASSERT_TRUE(test_path_exists(samples_path));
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
    TEST_ASSERT_TRUE(test_path_exists(TEST_ROOT "/20250101/samples.jsonl"));
    TEST_ASSERT_TRUE(test_path_exists(TEST_ROOT "/20250102/samples.jsonl"));
    return 0;
}

static int test_oldest_date_and_cleanup_accept_safe_directories_only(void) {
    storage_context_t storage;
    sensor_sample_t sample = canonical_sample();
    char oldest[9];

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_TRUE(test_make_directory(TEST_ROOT));
    TEST_ASSERT_TRUE(test_make_directory(TEST_ROOT "/20240101"));
    TEST_ASSERT_TRUE(test_make_directory(TEST_ROOT "/20231231"));
    TEST_ASSERT_TRUE(test_make_directory(TEST_ROOT "/20240230"));
    TEST_ASSERT_TRUE(test_make_directory(TEST_ROOT "/2024010x"));
    TEST_ASSERT_TRUE(test_make_directory(TEST_ROOT "/123456789"));
    TEST_ASSERT_EQ_INT(0, write_text(TEST_ROOT "/20220101", "not a directory"));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_open(&storage, TEST_ROOT, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_append(&storage, &sample));
    storage.min_free_bytes = UINT64_MAX;
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       storage_find_oldest_date(&storage, oldest));
    TEST_ASSERT_EQ_STR("20231231", oldest);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_CAPACITY_ERROR,
                       storage_enforce_space(&storage));
    TEST_ASSERT_TRUE(!test_path_exists(TEST_ROOT "/20231231"));
    TEST_ASSERT_TRUE(!test_path_exists(TEST_ROOT "/20240101"));
    TEST_ASSERT_TRUE(test_path_exists(TEST_ROOT "/20250101"));
    TEST_ASSERT_TRUE(test_path_exists(TEST_ROOT "/20240230"));
    TEST_ASSERT_TRUE(test_path_exists(TEST_ROOT "/2024010x"));
    TEST_ASSERT_TRUE(test_path_exists(TEST_ROOT "/123456789"));
    TEST_ASSERT_TRUE(test_path_exists(TEST_ROOT "/20220101"));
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

static int test_storage_accepts_utf8_root(void) {
    static const char root[] = "test-output/存储-根";
    static const char path[] = "test-output/存储-根/20250101/samples.jsonl";
    storage_context_t storage;
    sensor_sample_t sample = canonical_sample();
    char contents[512];

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_open(&storage, root, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_append(&storage, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_close(&storage));
    TEST_ASSERT_EQ_INT(0, read_text(path, contents, sizeof(contents)));
    TEST_ASSERT_TRUE(strstr(contents, "\"sequence\":42") != NULL);
    return 0;
}

static int test_recursive_cleanup_never_follows_external_directory_link(void) {
    static const char external[] = "test-external-protected";
    static const char protected_file[] = "test-external-protected/keep.txt";
    static const char links[] = TEST_ROOT "/links";
    static const char link_path[] = TEST_ROOT "/links/external-dir";
    int link_created = 0;

    TEST_ASSERT_EQ_INT(0, reset_root());
#ifdef _WIN32
    {
        wchar_t wide_external[32768];
        wchar_t absolute_external[32768];
        wchar_t wide_link[32768];

        TEST_ASSERT_TRUE(CreateDirectoryW(L"test-external-protected", NULL) != 0 ||
                         GetLastError() == ERROR_ALREADY_EXISTS);
        TEST_ASSERT_TRUE(test_make_directory(links));
        TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                           demo_fs_utf8_to_wide(external, wide_external,
                                                sizeof(wide_external) /
                                                    sizeof(wide_external[0])));
        TEST_ASSERT_TRUE(GetFullPathNameW(
                             wide_external,
                             (DWORD)(sizeof(absolute_external) /
                                     sizeof(absolute_external[0])),
                             absolute_external, NULL) > 0U);
        TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                           demo_fs_utf8_to_wide(link_path, wide_link,
                                                sizeof(wide_link) /
                                                    sizeof(wide_link[0])));
        link_created = CreateSymbolicLinkW(
                           wide_link, absolute_external,
                           SYMBOLIC_LINK_FLAG_DIRECTORY |
                               SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE) != 0;
    }
#else
    TEST_ASSERT_TRUE(mkdir(external, 0777) == 0 || errno == EEXIST);
    TEST_ASSERT_TRUE(test_make_directory(links));
    link_created = symlink("../../../test-external-protected", link_path) == 0;
#endif
    TEST_ASSERT_EQ_INT(0, write_text(protected_file, "keep"));
    TEST_ASSERT_EQ_INT(1, test_remove_tree(external));
    if (link_created) {
        TEST_ASSERT_EQ_INT(0, test_remove_tree(links));
        TEST_ASSERT_TRUE(test_path_exists(protected_file));
    } else {
        (void)puts("test_storage: symlink privilege unavailable; containment check used");
    }
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       demo_fs_remove_file_utf8(protected_file));
#ifdef _WIN32
    TEST_ASSERT_TRUE(RemoveDirectoryW(L"test-external-protected") != 0);
#else
    TEST_ASSERT_EQ_INT(0, rmdir(external));
#endif
    return 0;
}

int main(void) {
    TEST_RUN(test_sample_json_is_canonical_and_bounded);
    TEST_RUN(test_storage_creates_jsonl_and_appends_after_reopen);
    TEST_RUN(test_storage_root_reserves_longest_required_suffix);
    TEST_RUN(test_long_lexical_root_is_rejected_before_normalization);
    TEST_RUN(test_unwritable_root_returns_nonfatal_io_error);
    TEST_RUN(test_storage_rolls_over_at_next_utc_date);
    TEST_RUN(test_oldest_date_and_cleanup_accept_safe_directories_only);
    TEST_RUN(test_storage_accepts_utf8_root);
    TEST_RUN(test_recursive_cleanup_never_follows_external_directory_link);
    return 0;
}
