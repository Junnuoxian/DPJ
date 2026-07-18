#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "app_config.h"
#include "app_cli.h"
#include "app_runtime.h"
#include "app_runtime_internal.h"
#include "fs_io.h"
#include "test_harness.h"
#include "test_support.h"

#define TEST_ROOT "test-output/runtime"
#define TEST_SAMPLE_PATH TEST_ROOT "/20250101/samples.jsonl"
#define TEST_MQTT_PATH TEST_ROOT "/mqtt-outbox.jsonl"
#define TEST_CAN_PATH TEST_ROOT "/can-trace.log"
#define CLI_ROOT "test-output/runtime-cli"
#define CLI_CONFIG_PATH "test-output/runtime-cli.ini"

typedef struct injected_outputs {
    char calls[128];
    size_t call_count;
    int fail_storage;
    int fail_mqtt;
    int fail_can;
    int64_t wall_now_ms;
    int64_t wall_step_ms;
    int64_t monotonic_now_ms;
    uint32_t processing_ms;
    uint32_t wall_now_calls;
    uint32_t monotonic_now_calls;
    uint32_t sleep_calls;
    uint64_t slept_ms;
} injected_outputs_t;

static int reset_root(void) {
    return test_reset_directory(TEST_ROOT);
}

static int remove_empty_directory(const char *path) {
#ifdef _WIN32
    return RemoveDirectoryA(path) != 0 ? 0 : 1;
#else
    return rmdir(path) == 0 ? 0 : 1;
#endif
}

static int write_text(const char *path, const char *contents) {
    FILE *file = demo_fs_fopen_utf8(path, "wb");
    size_t length = strlen(contents);
    int failed;

    if (file == NULL) return 1;
    failed = fwrite(contents, 1U, length, file) != length;
    if (fflush(file) != 0) failed = 1;
    if (fclose(file) != 0) failed = 1;
    return failed;
}

static int read_text(const char *path, char *output, size_t capacity) {
    FILE *file;
    size_t count;
    int read_error;
    int close_result;

    if (capacity == 0U) return 1;
    file = demo_fs_fopen_utf8(path, "rb");
    if (file == NULL) return 1;
    count = fread(output, 1U, capacity - 1U, file);
    read_error = ferror(file);
    close_result = fclose(file);
    if (read_error != 0 || close_result != 0) return 1;
    output[count] = '\0';
    return 0;
}

static int read_stream(FILE *stream, char *output, size_t capacity) {
    size_t count;

    if (stream == NULL || capacity == 0U || fflush(stream) != 0 ||
        fseek(stream, 0L, SEEK_SET) != 0) {
        return 1;
    }
    count = fread(output, 1U, capacity - 1U, stream);
    if (ferror(stream) != 0) return 1;
    output[count] = '\0';
    return 0;
}

static int sample_file_exists_under(const char *root) {
#ifdef _WIN32
    WIN32_FIND_DATAA entry;
    HANDLE search;
    char pattern[512];
    char path[512];

    if (snprintf(pattern, sizeof(pattern), "%s/*", root) < 0) return 0;
    search = FindFirstFileA(pattern, &entry);
    if (search == INVALID_HANDLE_VALUE) return 0;
    do {
        if ((entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0U &&
            strcmp(entry.cFileName, ".") != 0 &&
            strcmp(entry.cFileName, "..") != 0 &&
            snprintf(path, sizeof(path), "%s/%s/samples.jsonl", root,
                     entry.cFileName) > 0 && test_path_exists(path)) {
            (void)FindClose(search);
            return 1;
        }
    } while (FindNextFileA(search, &entry) != 0);
    (void)FindClose(search);
    return 0;
#else
    DIR *directory = opendir(root);
    struct dirent *entry;
    char path[512];

    if (directory == NULL) return 0;
    while ((entry = readdir(directory)) != NULL) {
        if (snprintf(path, sizeof(path), "%s/%s/samples.jsonl", root,
                      entry->d_name) > 0 && test_path_exists(path)) {
            (void)closedir(directory);
            return 1;
        }
    }
    (void)closedir(directory);
    return 0;
#endif
}

static size_t count_lines(const char *text) {
    size_t count = 0U;

    while (*text != '\0') {
        if (*text == '\n') count++;
        text++;
    }
    return count;
}

static size_t count_occurrences(const char *text, const char *needle) {
    size_t count = 0U;
    size_t length = strlen(needle);

    while ((text = strstr(text, needle)) != NULL) {
        count++;
        text += length;
    }
    return count;
}

static void record_call(injected_outputs_t *outputs, char call) {
    if (outputs->call_count + 1U < sizeof(outputs->calls)) {
        outputs->calls[outputs->call_count++] = call;
        outputs->calls[outputs->call_count] = '\0';
    }
}

static demo_status_t injected_storage_append(void *context,
                                             storage_context_t *storage,
                                             const sensor_sample_t *sample) {
    injected_outputs_t *outputs = context;

    record_call(outputs, 'S');
    if (outputs->fail_storage) return DEMO_STATUS_IO_ERROR;
    outputs->monotonic_now_ms += outputs->processing_ms;
    return storage_append(storage, sample);
}

static demo_status_t injected_mqtt_publish(void *context, mqtt_sink_t *mqtt,
                                           const char *topic, uint8_t qos,
                                           const sensor_sample_t *sample) {
    injected_outputs_t *outputs = context;

    record_call(outputs, 'M');
    if (outputs->fail_mqtt) return DEMO_STATUS_IO_ERROR;
    return mqtt_sink_publish_sample(mqtt, topic, qos, sample);
}

static demo_status_t injected_can_send(void *context, can_sink_t *can,
                                       uint32_t sequence,
                                       const can_frame_t *frame) {
    injected_outputs_t *outputs = context;

    record_call(outputs, 'C');
    if (outputs->fail_can) return DEMO_STATUS_IO_ERROR;
    return can_sink_send(can, sequence, frame);
}

static int64_t injected_wall_now(void *context) {
    injected_outputs_t *outputs = context;
    int64_t result = outputs->wall_now_ms;

    outputs->wall_now_calls++;
    outputs->wall_now_ms += outputs->wall_step_ms;
    return result;
}

static int64_t injected_monotonic_now(void *context) {
    injected_outputs_t *outputs = context;

    outputs->monotonic_now_calls++;
    return outputs->monotonic_now_ms;
}

static void injected_sleep(void *context, uint32_t milliseconds) {
    injected_outputs_t *outputs = context;

    outputs->sleep_calls++;
    outputs->slept_ms += milliseconds;
    outputs->monotonic_now_ms += milliseconds;
}

static app_config_t test_config(void) {
    app_config_t config;

    app_config_defaults(&config);
    (void)snprintf(config.serial_number, sizeof(config.serial_number), "%s", "SN001");
    (void)snprintf(config.storage_root, sizeof(config.storage_root), "%s", TEST_ROOT);
    config.storage_min_free_bytes = 0U;
    return config;
}

static app_runtime_ops_t injected_operations(injected_outputs_t *outputs) {
    app_runtime_ops_t operations;

    operations.context = outputs;
    operations.storage_append = injected_storage_append;
    operations.mqtt_publish_sample = injected_mqtt_publish;
    operations.can_send = injected_can_send;
    operations.wall_now_ms = injected_wall_now;
    operations.monotonic_now_ms = injected_monotonic_now;
    operations.sleep_ms = injected_sleep;
    return operations;
}

static int assert_stats(const app_runtime_stats_t *stats,
                        uint64_t acquired, uint64_t stored,
                        uint64_t mqtt_published, uint64_t can_frames_sent,
                        uint64_t storage_errors, uint64_t mqtt_errors,
                        uint64_t can_errors) {
    TEST_ASSERT_EQ_INT(acquired, stats->acquired);
    TEST_ASSERT_EQ_INT(stored, stats->stored);
    TEST_ASSERT_EQ_INT(mqtt_published, stats->mqtt_published);
    TEST_ASSERT_EQ_INT(can_frames_sent, stats->can_frames_sent);
    TEST_ASSERT_EQ_INT(storage_errors, stats->storage_errors);
    TEST_ASSERT_EQ_INT(mqtt_errors, stats->mqtt_errors);
    TEST_ASSERT_EQ_INT(can_errors, stats->can_errors);
    return 0;
}

static int test_five_cycles_persist_publish_and_send_in_order(void) {
    app_config_t config = test_config();
    app_runtime_t runtime = APP_RUNTIME_INITIALIZER;
    injected_outputs_t outputs = {0};
    app_runtime_ops_t operations;
    char samples[2048];
    char mqtt[4096];
    char can[4096];

    outputs.wall_now_ms = 1735689600000LL;
    outputs.wall_step_ms = 17LL;
    outputs.monotonic_now_ms = 1000LL;
    outputs.processing_ms = 7U;
    operations = injected_operations(&outputs);
    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_open(&runtime, &config));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       app_runtime_open(&runtime, &config));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_runtime_set_ops(&runtime, &operations));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_runtime_run_cycles(&runtime, 5U));
    TEST_ASSERT_EQ_INT(5U, outputs.wall_now_calls);
    TEST_ASSERT_EQ_INT(5U, outputs.monotonic_now_calls);
    TEST_ASSERT_EQ_INT(4U, outputs.sleep_calls);
    TEST_ASSERT_EQ_INT(52U, outputs.slept_ms);
    TEST_ASSERT_EQ_STR("SMCCSMCCSMCCSMCCSMCC", outputs.calls);
    TEST_ASSERT_EQ_INT(0, assert_stats(&runtime.stats, 5U, 5U, 5U, 10U,
                                       0U, 0U, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_close(&runtime));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_close(&runtime));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_DISABLED,
                       app_runtime_process_one(&runtime, 1735689600100LL));

    TEST_ASSERT_EQ_INT(0, read_text(TEST_SAMPLE_PATH, samples, sizeof(samples)));
    TEST_ASSERT_EQ_INT(0, read_text(TEST_MQTT_PATH, mqtt, sizeof(mqtt)));
    TEST_ASSERT_EQ_INT(0, read_text(TEST_CAN_PATH, can, sizeof(can)));
    TEST_ASSERT_EQ_INT(5U, count_lines(samples));
    TEST_ASSERT_EQ_INT(5U, count_lines(mqtt));
    TEST_ASSERT_EQ_INT(10U, count_lines(can));
    TEST_ASSERT_TRUE(strstr(samples, "\"timestamp\":1735689600000") != NULL);
    TEST_ASSERT_TRUE(strstr(samples, "\"timestamp\":1735689600068") != NULL);
    for (unsigned sequence = 0U; sequence < 5U; ++sequence) {
        char sample_sequence[32];
        char mqtt_sequence[32];
        char can_sequence[32];

        (void)snprintf(sample_sequence, sizeof(sample_sequence),
                       "\"sequence\":%u", sequence);
        (void)snprintf(mqtt_sequence, sizeof(mqtt_sequence),
                       "{\"sequence\":%u,", sequence);
        (void)snprintf(can_sequence, sizeof(can_sequence),
                       "sequence=%u ", sequence);
        TEST_ASSERT_EQ_INT(1U, count_occurrences(samples, sample_sequence));
        TEST_ASSERT_EQ_INT(1U, count_occurrences(mqtt, mqtt_sequence));
        TEST_ASSERT_EQ_INT(2U, count_occurrences(can, can_sequence));
    }
    return 0;
}

static int test_mqtt_failure_does_not_block_can(void) {
    app_config_t config = test_config();
    app_runtime_t runtime = APP_RUNTIME_INITIALIZER;
    injected_outputs_t outputs = {0};
    app_runtime_ops_t operations;

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_open(&runtime, &config));
    outputs.fail_mqtt = 1;
    operations = injected_operations(&outputs);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_runtime_set_ops(&runtime, &operations));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_runtime_process_one(&runtime, 1735689600000LL));
    TEST_ASSERT_EQ_STR("SMCC", outputs.calls);
    TEST_ASSERT_EQ_INT(0, assert_stats(&runtime.stats, 1U, 1U, 0U, 2U,
                                       0U, 1U, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_close(&runtime));
    return 0;
}

static int test_can_failure_does_not_block_storage_or_mqtt(void) {
    app_config_t config = test_config();
    app_runtime_t runtime = APP_RUNTIME_INITIALIZER;
    injected_outputs_t outputs = {0};
    app_runtime_ops_t operations;

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_open(&runtime, &config));
    outputs.fail_can = 1;
    operations = injected_operations(&outputs);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_runtime_set_ops(&runtime, &operations));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_runtime_process_one(&runtime, 1735689600000LL));
    TEST_ASSERT_EQ_STR("SMCC", outputs.calls);
    TEST_ASSERT_EQ_INT(0, assert_stats(&runtime.stats, 1U, 1U, 1U, 0U,
                                       0U, 0U, 2U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_close(&runtime));
    return 0;
}

static int test_storage_failure_skips_both_external_outputs(void) {
    app_config_t config = test_config();
    app_runtime_t runtime = APP_RUNTIME_INITIALIZER;
    injected_outputs_t outputs = {0};
    app_runtime_ops_t operations;

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_open(&runtime, &config));
    outputs.fail_storage = 1;
    operations = injected_operations(&outputs);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_runtime_set_ops(&runtime, &operations));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_IO_ERROR,
                       app_runtime_process_one(&runtime, 1735689600000LL));
    TEST_ASSERT_EQ_STR("S", outputs.calls);
    TEST_ASSERT_EQ_INT(0, assert_stats(&runtime.stats, 1U, 0U, 0U, 0U,
                                       1U, 0U, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_close(&runtime));
    return 0;
}

static int test_cycles_and_internal_operations_are_bounded(void) {
    app_config_t config = test_config();
    app_runtime_t runtime = APP_RUNTIME_INITIALIZER;
    app_runtime_ops_t invalid_operations = {0};

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_open(&runtime, &config));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       app_runtime_run_cycles(&runtime, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       app_runtime_run_cycles(&runtime, 100001U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       app_runtime_set_ops(&runtime, &invalid_operations));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_close(&runtime));
    return 0;
}

static int test_monotonic_deadline_overflow_is_rejected_before_processing(void) {
    app_config_t config = test_config();
    app_runtime_t runtime = APP_RUNTIME_INITIALIZER;
    injected_outputs_t outputs = {0};
    app_runtime_ops_t operations;

    config.sample_interval_ms = 60000U;
    config.publish_interval_ms = 60000U;
    outputs.wall_now_ms = 1735689600000LL;
    outputs.monotonic_now_ms = INT64_MAX - 1000LL;
    operations = injected_operations(&outputs);
    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_open(&runtime, &config));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_set_ops(&runtime, &operations));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_CAPACITY_ERROR,
                       app_runtime_run_cycles(&runtime, 2U));
    TEST_ASSERT_EQ_INT(0U, outputs.wall_now_calls);
    TEST_ASSERT_EQ_INT(1U, outputs.monotonic_now_calls);
    TEST_ASSERT_EQ_INT(0U, outputs.sleep_calls);
    TEST_ASSERT_EQ_INT(0, assert_stats(&runtime.stats, 0U, 0U, 0U, 0U,
                                       0U, 0U, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_close(&runtime));
    return 0;
}

static int test_partial_open_failures_release_real_file_resources(void) {
    app_config_t config = test_config();
    app_runtime_t runtime = APP_RUNTIME_INITIALIZER;

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_TRUE(test_make_directory(TEST_ROOT));
    TEST_ASSERT_TRUE(test_make_directory(TEST_MQTT_PATH));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_IO_ERROR, app_runtime_open(&runtime, &config));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_close(&runtime));
    TEST_ASSERT_EQ_INT(0, remove_empty_directory(TEST_MQTT_PATH));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_open(&runtime, &config));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_close(&runtime));

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_TRUE(test_make_directory(TEST_ROOT));
    TEST_ASSERT_TRUE(test_make_directory(TEST_CAN_PATH));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_IO_ERROR, app_runtime_open(&runtime, &config));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_close(&runtime));
    TEST_ASSERT_EQ_INT(0, remove(TEST_MQTT_PATH));
    TEST_ASSERT_EQ_INT(0, remove_empty_directory(TEST_CAN_PATH));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_open(&runtime, &config));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_close(&runtime));
    return 0;
}

static uint32_t allocator_allocations;
static uint32_t allocator_frees;

static void *failing_allocate(size_t size) {
    (void)size;
    return NULL;
}

static void *tracking_allocate(size_t size) {
    allocator_allocations++;
    return malloc(size);
}

static void tracking_free(void *pointer) {
    allocator_frees++;
    free(pointer);
}

static int test_pimpl_allocator_failure_cleanup_and_stats_lifecycle(void) {
    app_config_t config = test_config();
    app_runtime_t runtime = APP_RUNTIME_INITIALIZER;

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_EQ_INT(DEMO_STATUS_CAPACITY_ERROR,
                       app_runtime_open_with_allocator(
                           &runtime, &config, failing_allocate, tracking_free));
    TEST_ASSERT_TRUE(runtime.state == NULL);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_close(&runtime));

    allocator_allocations = 0U;
    allocator_frees = 0U;
    TEST_ASSERT_TRUE(test_make_directory(TEST_ROOT));
    TEST_ASSERT_TRUE(test_make_directory(TEST_CAN_PATH));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_IO_ERROR,
                       app_runtime_open_with_allocator(
                           &runtime, &config, tracking_allocate, tracking_free));
    TEST_ASSERT_EQ_INT(1U, allocator_allocations);
    TEST_ASSERT_EQ_INT(1U, allocator_frees);
    TEST_ASSERT_TRUE(runtime.state == NULL);
    TEST_ASSERT_EQ_INT(0, test_remove_tree(TEST_CAN_PATH));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_runtime_open_with_allocator(
                           &runtime, &config, tracking_allocate, tracking_free));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_runtime_process_one(&runtime, 1735689600000LL));
    TEST_ASSERT_EQ_INT(1U, runtime.stats.acquired);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_close(&runtime));
    TEST_ASSERT_TRUE(runtime.state == NULL);
    TEST_ASSERT_EQ_INT(2U, allocator_frees);
    TEST_ASSERT_EQ_INT(1U, runtime.stats.acquired);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_close(&runtime));
    TEST_ASSERT_EQ_INT(2U, allocator_frees);
    return 0;
}

static int test_two_starts_preserve_outbox_and_continue_sequence(void) {
    app_config_t config = test_config();
    app_runtime_t runtime = APP_RUNTIME_INITIALIZER;
    char samples[2048];
    char mqtt[4096];

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_open(&runtime, &config));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_runtime_process_one(&runtime, 1735689600000LL));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_runtime_process_one(&runtime, 1735689600020LL));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_close(&runtime));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_open(&runtime, &config));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_runtime_process_one(&runtime, 1735689600040LL));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_runtime_process_one(&runtime, 1735689600060LL));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_close(&runtime));
    TEST_ASSERT_EQ_INT(0, read_text(TEST_SAMPLE_PATH, samples, sizeof(samples)));
    TEST_ASSERT_EQ_INT(0, read_text(TEST_MQTT_PATH, mqtt, sizeof(mqtt)));
    TEST_ASSERT_EQ_INT(4U, count_lines(samples));
    TEST_ASSERT_EQ_INT(4U, count_lines(mqtt));
    for (unsigned int sequence = 0U; sequence < 4U; ++sequence) {
        char token[32];

        TEST_ASSERT_TRUE(snprintf(token, sizeof(token),
                                  "{\"sequence\":%u,", sequence) > 0);
        TEST_ASSERT_EQ_INT(1U, count_occurrences(mqtt, token));
    }
    return 0;
}

static int test_can_open_failure_does_not_modify_existing_outbox(void) {
    static const char existing[] = "{\"existing\":true}\n";
    app_config_t config = test_config();
    app_runtime_t runtime = APP_RUNTIME_INITIALIZER;
    char contents[128];

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_TRUE(test_make_directory(TEST_ROOT));
    TEST_ASSERT_EQ_INT(0, write_text(TEST_MQTT_PATH, existing));
    TEST_ASSERT_TRUE(test_make_directory(TEST_CAN_PATH));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_IO_ERROR, app_runtime_open(&runtime, &config));
    TEST_ASSERT_TRUE(runtime.state == NULL);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_close(&runtime));
    TEST_ASSERT_EQ_INT(0, read_text(TEST_MQTT_PATH, contents, sizeof(contents)));
    TEST_ASSERT_EQ_STR(existing, contents);
    return 0;
}

static int test_runtime_writes_all_outputs_below_utf8_root(void) {
    static const char root[] = "test-output/中文-runtime";
    app_config_t config = test_config();
    app_runtime_t runtime = APP_RUNTIME_INITIALIZER;
    char path[512];

    TEST_ASSERT_EQ_INT(0, test_reset_directory(root));
    TEST_ASSERT_TRUE(snprintf(config.storage_root, sizeof(config.storage_root),
                              "%s", root) > 0);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_open(&runtime, &config));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_runtime_process_one(&runtime, 1735689600000LL));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_close(&runtime));
    TEST_ASSERT_TRUE(snprintf(path, sizeof(path), "%s/20250101/samples.jsonl",
                              root) > 0);
    TEST_ASSERT_TRUE(test_path_exists(path));
    TEST_ASSERT_TRUE(snprintf(path, sizeof(path), "%s/mqtt-outbox.jsonl",
                              root) > 0);
    TEST_ASSERT_TRUE(test_path_exists(path));
    TEST_ASSERT_TRUE(snprintf(path, sizeof(path), "%s/can-trace.log", root) > 0);
    TEST_ASSERT_TRUE(test_path_exists(path));
    return 0;
}

static int test_cli_accepts_only_help_or_complete_bounded_options(void) {
    char *help[] = {"okmx8mm-demo.exe", "--help"};
    char *unknown[] = {"okmx8mm-demo.exe", "--unknown"};
    char *missing_cycles[] = {"okmx8mm-demo.exe", "--config", "config/demo.ini"};
    char *missing_config[] = {"okmx8mm-demo.exe", "--cycles", "5"};
    char *zero_cycles[] = {"okmx8mm-demo.exe", "--config", "config/demo.ini",
                           "--cycles", "0"};
    char *excess_cycles[] = {"okmx8mm-demo.exe", "--config", "config/demo.ini",
                             "--cycles", "100001"};
    char *invalid_cycles[] = {"okmx8mm-demo.exe", "--config", "config/demo.ini",
                              "--cycles", "5x"};
    char *missing_file[] = {"okmx8mm-demo.exe", "--config", "missing-demo.ini",
                            "--cycles", "5"};
    FILE *output = tmpfile();
    FILE *error = tmpfile();

    TEST_ASSERT_TRUE(output != NULL);
    TEST_ASSERT_TRUE(error != NULL);
    TEST_ASSERT_EQ_INT(0, app_cli_run(2, help, output, error));
    TEST_ASSERT_EQ_INT(2, app_cli_run(2, unknown, output, error));
    TEST_ASSERT_EQ_INT(2, app_cli_run(3, missing_cycles, output, error));
    TEST_ASSERT_EQ_INT(2, app_cli_run(3, missing_config, output, error));
    TEST_ASSERT_EQ_INT(2, app_cli_run(5, zero_cycles, output, error));
    TEST_ASSERT_EQ_INT(2, app_cli_run(5, excess_cycles, output, error));
    TEST_ASSERT_EQ_INT(2, app_cli_run(5, invalid_cycles, output, error));
    TEST_ASSERT_EQ_INT(3, app_cli_run(5, missing_file, output, error));
    TEST_ASSERT_EQ_INT(0, fclose(output));
    TEST_ASSERT_EQ_INT(0, fclose(error));
    return 0;
}

static int test_cli_valid_run_prints_all_counters_and_uses_configured_root(void) {
    static const char config_text[] =
        "serial_number=CLI001\n"
        "sample_interval_ms=1\n"
        "publish_interval_ms=1\n"
        "storage_root=" CLI_ROOT "\n"
        "storage_min_free_bytes=0\n";
    static const char expected_summary[] =
        "acquired=1 stored=1 mqtt_published=1 can_frames_sent=2 "
        "storage_errors=0 mqtt_errors=0 can_errors=0\n";
    char *arguments[] = {"okmx8mm-demo.exe", "--config", CLI_CONFIG_PATH,
                         "--cycles", "1"};
    char summary[256];
    FILE *output;
    FILE *error;

    TEST_ASSERT_EQ_INT(0, test_remove_tree(CLI_ROOT));
    (void)remove(CLI_CONFIG_PATH);
    TEST_ASSERT_TRUE(test_make_directory("test-output"));
    TEST_ASSERT_EQ_INT(0, write_text(CLI_CONFIG_PATH, config_text));
    output = tmpfile();
    error = tmpfile();
    TEST_ASSERT_TRUE(output != NULL);
    TEST_ASSERT_TRUE(error != NULL);
    TEST_ASSERT_EQ_INT(0, app_cli_run(5, arguments, output, error));
    TEST_ASSERT_EQ_INT(0, read_stream(output, summary, sizeof(summary)));
    TEST_ASSERT_EQ_STR(expected_summary, summary);
    TEST_ASSERT_TRUE(test_path_exists(CLI_ROOT "/mqtt-outbox.jsonl"));
    TEST_ASSERT_TRUE(test_path_exists(CLI_ROOT "/can-trace.log"));
    TEST_ASSERT_TRUE(sample_file_exists_under(CLI_ROOT));
    TEST_ASSERT_EQ_INT(0, fclose(output));
    TEST_ASSERT_EQ_INT(0, fclose(error));
    return 0;
}

int main(void) {
    TEST_RUN(test_five_cycles_persist_publish_and_send_in_order);
    TEST_RUN(test_mqtt_failure_does_not_block_can);
    TEST_RUN(test_can_failure_does_not_block_storage_or_mqtt);
    TEST_RUN(test_storage_failure_skips_both_external_outputs);
    TEST_RUN(test_cycles_and_internal_operations_are_bounded);
    TEST_RUN(test_monotonic_deadline_overflow_is_rejected_before_processing);
    TEST_RUN(test_partial_open_failures_release_real_file_resources);
    TEST_RUN(test_pimpl_allocator_failure_cleanup_and_stats_lifecycle);
    TEST_RUN(test_two_starts_preserve_outbox_and_continue_sequence);
    TEST_RUN(test_can_open_failure_does_not_modify_existing_outbox);
    TEST_RUN(test_runtime_writes_all_outputs_below_utf8_root);
    TEST_RUN(test_cli_accepts_only_help_or_complete_bounded_options);
    TEST_RUN(test_cli_valid_run_prints_all_counters_and_uses_configured_root);
    puts("test_app_runtime: PASS");
    return 0;
}
