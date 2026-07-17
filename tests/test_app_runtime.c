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

#include "app_config.h"
#include "app_cli.h"
#include "app_runtime.h"
#include "test_harness.h"

#define TEST_ROOT "test-output/runtime"
#define TEST_SAMPLE_PATH TEST_ROOT "/20250101/samples.jsonl"
#define TEST_MQTT_PATH TEST_ROOT "/mqtt-outbox.jsonl"
#define TEST_CAN_PATH TEST_ROOT "/can-trace.log"

typedef struct injected_outputs {
    char calls[128];
    size_t call_count;
    int fail_storage;
    int fail_mqtt;
    int fail_can;
} injected_outputs_t;

typedef struct injected_clock {
    int64_t next_ms;
    int64_t step_ms;
    uint32_t calls;
} injected_clock_t;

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

    if (attributes == INVALID_FILE_ATTRIBUTES) return 0;
    if ((attributes & FILE_ATTRIBUTE_DIRECTORY) == 0U) {
        return DeleteFileA(path) != 0 ? 0 : 1;
    }
    if (snprintf(pattern, sizeof(pattern), "%s/*", path) < 0) return 1;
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
    DIR *directory = opendir(path);
    struct dirent *entry;

    if (directory == NULL) return errno == ENOENT ? 0 : 1;
    while ((entry = readdir(directory)) != NULL) {
        char child[512];
        struct stat details;

        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;
        if (snprintf(child, sizeof(child), "%s/%s", path, entry->d_name) < 0 ||
            stat(child, &details) != 0) {
            (void)closedir(directory);
            return 1;
        }
        if (S_ISDIR(details.st_mode)) {
            if (remove_tree(child) != 0) {
                (void)closedir(directory);
                return 1;
            }
        } else if (remove(child) != 0) {
            (void)closedir(directory);
            return 1;
        }
    }
    if (closedir(directory) != 0) return 1;
    return rmdir(path) == 0 ? 0 : 1;
#endif
}

static int reset_root(void) {
    if (remove_tree(TEST_ROOT) != 0) return 1;
    if (!make_directory("test-output")) return 1;
    return 0;
}

static int read_text(const char *path, char *output, size_t capacity) {
    FILE *file;
    size_t count;
    int read_error;
    int close_result;

    if (capacity == 0U) return 1;
    file = fopen(path, "rb");
    if (file == NULL) return 1;
    count = fread(output, 1U, capacity - 1U, file);
    read_error = ferror(file);
    close_result = fclose(file);
    if (read_error != 0 || close_result != 0) return 1;
    output[count] = '\0';
    return 0;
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

static int64_t injected_now(void *context) {
    injected_clock_t *clock = context;
    int64_t result = clock->next_ms;

    clock->next_ms += clock->step_ms;
    clock->calls++;
    return result;
}

static app_config_t test_config(void) {
    app_config_t config;

    app_config_defaults(&config);
    (void)snprintf(config.serial_number, sizeof(config.serial_number), "%s", "SN001");
    (void)snprintf(config.storage_root, sizeof(config.storage_root), "%s", TEST_ROOT);
    config.storage_min_free_bytes = 0U;
    return config;
}

static app_runtime_output_operations_t injected_operations(injected_outputs_t *outputs) {
    app_runtime_output_operations_t operations;

    operations.context = outputs;
    operations.storage_append = injected_storage_append;
    operations.mqtt_publish_sample = injected_mqtt_publish;
    operations.can_send = injected_can_send;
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
    app_runtime_output_operations_t operations = injected_operations(&outputs);
    injected_clock_t clock = {1735689600000LL, 20LL, 0U};
    char samples[2048];
    char mqtt[4096];
    char can[4096];

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_open(&runtime, &config));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       app_runtime_open(&runtime, &config));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_runtime_set_output_operations(&runtime, &operations));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_runtime_run_cycles(&runtime, 5U, injected_now, &clock));
    TEST_ASSERT_EQ_INT(5U, clock.calls);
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
    app_runtime_output_operations_t operations;

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_open(&runtime, &config));
    outputs.fail_mqtt = 1;
    operations = injected_operations(&outputs);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_runtime_set_output_operations(&runtime, &operations));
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
    app_runtime_output_operations_t operations;

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_open(&runtime, &config));
    outputs.fail_can = 1;
    operations = injected_operations(&outputs);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_runtime_set_output_operations(&runtime, &operations));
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
    app_runtime_output_operations_t operations;

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_open(&runtime, &config));
    outputs.fail_storage = 1;
    operations = injected_operations(&outputs);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_runtime_set_output_operations(&runtime, &operations));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_IO_ERROR,
                       app_runtime_process_one(&runtime, 1735689600000LL));
    TEST_ASSERT_EQ_STR("S", outputs.calls);
    TEST_ASSERT_EQ_INT(0, assert_stats(&runtime.stats, 1U, 0U, 0U, 0U,
                                       1U, 0U, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_close(&runtime));
    return 0;
}

static int test_cycles_and_output_operations_are_bounded(void) {
    app_config_t config = test_config();
    app_runtime_t runtime = APP_RUNTIME_INITIALIZER;
    app_runtime_output_operations_t invalid_operations = {0};
    injected_clock_t clock = {1735689600000LL, 20LL, 0U};

    TEST_ASSERT_EQ_INT(0, reset_root());
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_open(&runtime, &config));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       app_runtime_run_cycles(&runtime, 0U, injected_now, &clock));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       app_runtime_run_cycles(&runtime, 100001U, injected_now, &clock));
    TEST_ASSERT_EQ_INT(0U, clock.calls);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       app_runtime_set_output_operations(&runtime,
                                                         &invalid_operations));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, app_runtime_close(&runtime));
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

int main(void) {
    TEST_RUN(test_five_cycles_persist_publish_and_send_in_order);
    TEST_RUN(test_mqtt_failure_does_not_block_can);
    TEST_RUN(test_can_failure_does_not_block_storage_or_mqtt);
    TEST_RUN(test_storage_failure_skips_both_external_outputs);
    TEST_RUN(test_cycles_and_output_operations_are_bounded);
    TEST_RUN(test_cli_accepts_only_help_or_complete_bounded_options);
    puts("test_app_runtime: PASS");
    return 0;
}
