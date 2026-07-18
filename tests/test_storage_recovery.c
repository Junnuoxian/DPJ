#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "crc32.h"
#include "fs_io.h"
#include "sample_json.h"
#include "storage.h"
#include "storage_internal.h"
#include "test_harness.h"
#include "test_support.h"

#define RECOVERY_ROOT "test-output/storage-recovery"
#define SAMPLE_PATH RECOVERY_ROOT "/20250101/samples.jsonl"
#define CURSOR_PATH RECOVERY_ROOT "/storage.cursor"

typedef struct fake_io {
    size_t write_calls;
    size_t free_calls;
    uint64_t free_values[4];
    size_t free_value_count;
    int short_write;
} fake_io_t;

static sensor_sample_t sample_with_sequence(uint32_t sequence) {
    sensor_sample_t sample = {0};

    sample.timestamp_ms = 1735689600000LL;
    sample.sequence = sequence;
    sample.valid_channels = SENSOR_ALL_CHANNELS_MASK;
    for (size_t index = 0U; index < SENSOR_CHANNEL_COUNT; ++index) {
        sample.values[index] = (int16_t)(100 + (int)index);
    }
    return sample;
}

static int write_bytes(const char *path, const char *mode,
                       const void *data, size_t size) {
    FILE *file = demo_fs_fopen_utf8(path, mode);
    int failed;

    if (file == NULL) return 1;
    failed = fwrite(data, 1U, size, file) != size;
    if (fflush(file) != 0) failed = 1;
    if (fclose(file) != 0) failed = 1;
    return failed;
}

static int read_bytes(const char *path, char *output, size_t capacity,
                      size_t *size) {
    FILE *file = demo_fs_fopen_utf8(path, "rb");
    size_t count;
    int failed;

    if (file == NULL || capacity == 0U) return 1;
    count = fread(output, 1U, capacity - 1U, file);
    failed = ferror(file) != 0 || fclose(file) != 0;
    if (failed) return 1;
    output[count] = '\0';
    *size = count;
    return 0;
}

static int append_canonical_line(const sensor_sample_t *sample) {
    char json[256];
    size_t length;

    if (sample_json_encode(sample, json, sizeof(json), &length) !=
        DEMO_STATUS_OK) {
        return 1;
    }
    json[length++] = '\n';
    return write_bytes(SAMPLE_PATH, "ab", json, length);
}

static size_t fake_write(void *context, FILE *file,
                         const void *data, size_t size) {
    fake_io_t *io = context;

    io->write_calls++;
    if (io->short_write && size > 0U) return size - 1U;
    return fwrite(data, 1U, size, file);
}

static int fake_flush(void *context, FILE *file) {
    (void)context;
    return fflush(file);
}

static demo_status_t fake_free(void *context, const char *path,
                               uint64_t *free_bytes) {
    fake_io_t *io = context;
    size_t index = io->free_calls++;

    (void)path;
    if (io->free_value_count == 0U) return DEMO_STATUS_IO_ERROR;
    if (index >= io->free_value_count) index = io->free_value_count - 1U;
    *free_bytes = io->free_values[index];
    return DEMO_STATUS_OK;
}

static storage_io_ops_t fake_ops(fake_io_t *io) {
    storage_io_ops_t ops;

    ops.context = io;
    ops.write_bytes = fake_write;
    ops.flush_file = fake_flush;
    ops.free_bytes = fake_free;
    return ops;
}

static int test_cursor_is_bound_to_last_durable_line_and_rejects_rollback(void) {
    storage_context_t storage;
    storage_cursor_t first;
    storage_cursor_t second;
    sensor_sample_t sample = sample_with_sequence(10U);
    char saved_cursor[512];
    size_t saved_size;

    TEST_ASSERT_EQ_INT(0, test_reset_directory(RECOVERY_ROOT));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_open(&storage, RECOVERY_ROOT, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_append(&storage, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_load_cursor(&storage, &first));
    TEST_ASSERT_EQ_STR("20250101", first.date);
    TEST_ASSERT_EQ_STR("samples.jsonl", first.file_name);
    TEST_ASSERT_TRUE(first.byte_offset > 0U);
    TEST_ASSERT_EQ_INT(10U, first.sequence);
    TEST_ASSERT_EQ_INT(0, read_bytes(CURSOR_PATH, saved_cursor,
                                     sizeof(saved_cursor), &saved_size));

    sample.sequence = 11U;
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_append(&storage, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_load_cursor(&storage, &second));
    TEST_ASSERT_TRUE(second.byte_offset > first.byte_offset);
    TEST_ASSERT_EQ_INT(11U, second.sequence);
    TEST_ASSERT_EQ_INT(0, write_bytes(CURSOR_PATH, "wb", saved_cursor, saved_size));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_CRC_ERROR,
                       storage_load_cursor(&storage, &second));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_close(&storage));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_CRC_ERROR,
                       storage_open(&storage, RECOVERY_ROOT, 0U));
    return 0;
}

static int test_partial_and_malformed_final_tail_are_truncated(void) {
    storage_context_t storage;
    sensor_sample_t sample = sample_with_sequence(0U);
    uint32_t next_sequence = 99U;
    char before[1024];
    char after[1024];
    size_t before_size;
    size_t after_size;

    TEST_ASSERT_EQ_INT(0, test_reset_directory(RECOVERY_ROOT));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_open(&storage, RECOVERY_ROOT, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_append(&storage, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_close(&storage));
    TEST_ASSERT_EQ_INT(0, read_bytes(SAMPLE_PATH, before, sizeof(before),
                                     &before_size));
    TEST_ASSERT_EQ_INT(0, write_bytes(SAMPLE_PATH, "ab", "{\"partial\":", 11U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_open(&storage, RECOVERY_ROOT, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       storage_next_sequence(&storage, &next_sequence));
    TEST_ASSERT_EQ_INT(1U, next_sequence);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_close(&storage));
    TEST_ASSERT_EQ_INT(0, read_bytes(SAMPLE_PATH, after, sizeof(after), &after_size));
    TEST_ASSERT_EQ_INT(before_size, after_size);
    TEST_ASSERT_TRUE(memcmp(before, after, before_size) == 0);

    TEST_ASSERT_EQ_INT(0, write_bytes(SAMPLE_PATH, "ab", "not-json\n", 9U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_open(&storage, RECOVERY_ROOT, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_close(&storage));
    TEST_ASSERT_EQ_INT(0, read_bytes(SAMPLE_PATH, after, sizeof(after), &after_size));
    TEST_ASSERT_EQ_INT(before_size, after_size);
    return 0;
}

static int flip_first_matching_byte(const char *path, char expected,
                                    char replacement) {
    FILE *file = demo_fs_fopen_utf8(path, "r+b");
    int value;

    if (file == NULL) return 1;
    do {
        value = fgetc(file);
    } while (value != EOF && value != (unsigned char)expected);
    if (value == EOF || fseek(file, -1L, SEEK_CUR) != 0 ||
        fputc(replacement, file) == EOF || fflush(file) != 0 ||
        fclose(file) != 0) {
        return 1;
    }
    return 0;
}

static int test_cursor_checksum_tamper_and_line_mismatch_are_rejected(void) {
    storage_context_t storage;
    storage_cursor_t cursor;
    sensor_sample_t sample = sample_with_sequence(0U);

    TEST_ASSERT_EQ_INT(0, test_reset_directory(RECOVERY_ROOT));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_open(&storage, RECOVERY_ROOT, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_append(&storage, &sample));
    TEST_ASSERT_EQ_INT(0, flip_first_matching_byte(CURSOR_PATH, 'd', 'x'));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_CRC_ERROR,
                       storage_load_cursor(&storage, &cursor));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_close(&storage));

    TEST_ASSERT_EQ_INT(0, test_reset_directory(RECOVERY_ROOT));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_open(&storage, RECOVERY_ROOT, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_append(&storage, &sample));
    TEST_ASSERT_EQ_INT(0, flip_first_matching_byte(SAMPLE_PATH, '1', '2'));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_CRC_ERROR,
                       storage_load_cursor(&storage, &cursor));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_close(&storage));
    return 0;
}

static int test_middle_corruption_is_rejected(void) {
    storage_context_t storage;
    sensor_sample_t sample = sample_with_sequence(0U);

    TEST_ASSERT_EQ_INT(0, test_reset_directory(RECOVERY_ROOT));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_open(&storage, RECOVERY_ROOT, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_append(&storage, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_close(&storage));
    TEST_ASSERT_EQ_INT(0, write_bytes(SAMPLE_PATH, "ab", "not-json\n", 9U));
    sample.sequence = 1U;
    TEST_ASSERT_EQ_INT(0, append_canonical_line(&sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_FORMAT_ERROR,
                       storage_open(&storage, RECOVERY_ROOT, 0U));
    return 0;
}

static int test_append_uses_one_logical_write_and_enforces_space(void) {
    storage_context_t storage;
    sensor_sample_t sample = sample_with_sequence(0U);
    fake_io_t io = {0};
    storage_io_ops_t ops = fake_ops(&io);

    TEST_ASSERT_EQ_INT(0, test_reset_directory(RECOVERY_ROOT));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       storage_open(&storage, RECOVERY_ROOT, 100U));
    io.free_values[0] = 50U;
    io.free_value_count = 1U;
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_set_io_ops(&storage, &ops));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_CAPACITY_ERROR,
                       storage_append(&storage, &sample));
    TEST_ASSERT_EQ_INT(1U, io.free_calls);
    TEST_ASSERT_TRUE(!test_path_exists(SAMPLE_PATH));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_close(&storage));

    TEST_ASSERT_EQ_INT(0, test_reset_directory(RECOVERY_ROOT));
    TEST_ASSERT_TRUE(test_make_directory(RECOVERY_ROOT "/20240101"));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       storage_open(&storage, RECOVERY_ROOT, 100U));
    memset(&io, 0, sizeof(io));
    io.free_values[0] = 50U;
    io.free_values[1] = 150U;
    io.free_value_count = 2U;
    ops = fake_ops(&io);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_set_io_ops(&storage, &ops));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_append(&storage, &sample));
    TEST_ASSERT_EQ_INT(2U, io.free_calls);
    TEST_ASSERT_EQ_INT(1U, io.write_calls);
    TEST_ASSERT_TRUE(!test_path_exists(RECOVERY_ROOT "/20240101"));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_close(&storage));

    TEST_ASSERT_EQ_INT(0, test_reset_directory(RECOVERY_ROOT));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_open(&storage, RECOVERY_ROOT, 0U));
    memset(&io, 0, sizeof(io));
    io.short_write = 1;
    io.free_values[0] = UINT64_MAX;
    io.free_value_count = 1U;
    ops = fake_ops(&io);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_set_io_ops(&storage, &ops));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_IO_ERROR,
                       storage_append(&storage, &sample));
    TEST_ASSERT_EQ_INT(1U, io.write_calls);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, storage_close(&storage));
    return 0;
}

int main(void) {
    TEST_RUN(test_cursor_is_bound_to_last_durable_line_and_rejects_rollback);
    TEST_RUN(test_partial_and_malformed_final_tail_are_truncated);
    TEST_RUN(test_cursor_checksum_tamper_and_line_mismatch_are_rejected);
    TEST_RUN(test_middle_corruption_is_rejected);
    TEST_RUN(test_append_uses_one_logical_write_and_enforces_space);
    return 0;
}
