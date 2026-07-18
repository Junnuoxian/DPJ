#include <stdio.h>
#include <string.h>

#include "can_codec.h"
#include "can_sink.h"
#include "demo_status.h"
#include "fs_io.h"
#include "fs_utils.h"
#include "sensor_sample.h"
#include "test_harness.h"

static int test_sensor_frames_have_exact_big_endian_bytes(void) {
    static const uint8_t first_expected[8] = {
        0x00U, 0x7BU, 0xFEU, 0x38U, 0x7FU, 0xFFU, 0x00U, 0x00U
    };
    static const uint8_t second_expected[8] = {
        0x80U, 0x00U, 0x00U, 0x00U, 0x00U, 0x2AU, 0x00U, 0x00U
    };
    sensor_sample_t sample = {0};
    can_frame_t frames[2];

    sample.values[0] = 123;
    sample.values[1] = -456;
    sample.values[2] = 32767;
    sample.values[3] = -32768;
    sample.values[4] = 0;
    sample.values[5] = 42;
    sample.valid_channels = SENSOR_ALL_CHANNELS_MASK;

    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, can_encode_sensor_frames(&sample, frames));
    TEST_ASSERT_EQ_INT(0x300U, frames[0].id);
    TEST_ASSERT_EQ_INT(8U, frames[0].dlc);
    TEST_ASSERT_EQ_INT(0, frames[0].extended);
    TEST_ASSERT_TRUE(memcmp(first_expected, frames[0].data, sizeof(first_expected)) == 0);
    TEST_ASSERT_EQ_INT(0x301U, frames[1].id);
    TEST_ASSERT_EQ_INT(8U, frames[1].dlc);
    TEST_ASSERT_EQ_INT(0, frames[1].extended);
    TEST_ASSERT_TRUE(memcmp(second_expected, frames[1].data, sizeof(second_expected)) == 0);
    return 0;
}

static int test_trace_reopen_preserves_existing_utf8_file(void) {
    static const char path[] = "test-output/can-轨迹.log";
    static const char sentinel[] = "existing\n";
    can_sink_t sink;
    can_frame_t frames[2];
    sensor_sample_t sample = {0};
    char contents[1024];
    size_t count;
    FILE *file;

    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       demo_fs_create_directories("test-output"));
    file = demo_fs_fopen_utf8(path, "wb");
    TEST_ASSERT_TRUE(file != NULL);
    TEST_ASSERT_TRUE(fwrite(sentinel, 1U, sizeof(sentinel) - 1U, file) ==
                     sizeof(sentinel) - 1U);
    TEST_ASSERT_EQ_INT(0, fflush(file));
    TEST_ASSERT_EQ_INT(0, fclose(file));
    sample.valid_channels = SENSOR_ALL_CHANNELS_MASK;
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, can_encode_sensor_frames(&sample, frames));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, can_sink_initialize(&sink));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, can_sink_open(&sink, path));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, can_sink_send(&sink, 9U, &frames[0]));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, can_sink_send(&sink, 9U, &frames[1]));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, can_sink_close(&sink));
    file = demo_fs_fopen_utf8(path, "rb");
    TEST_ASSERT_TRUE(file != NULL);
    count = fread(contents, 1U, sizeof(contents) - 1U, file);
    TEST_ASSERT_EQ_INT(0, ferror(file));
    TEST_ASSERT_EQ_INT(0, fclose(file));
    contents[count] = '\0';
    TEST_ASSERT_TRUE(strncmp(contents, sentinel, sizeof(sentinel) - 1U) == 0);
    TEST_ASSERT_TRUE(strstr(contents, "sequence=9 id=0x300") != NULL);
    TEST_ASSERT_TRUE(strstr(contents, "sequence=9 id=0x301") != NULL);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, demo_fs_remove_file_utf8(path));
    return 0;
}

static int test_sensor_frames_reject_incomplete_samples(void) {
    sensor_sample_t sample = {0};
    can_frame_t frames[2];

    sample.valid_channels = SENSOR_ALL_CHANNELS_MASK - 1U;
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       can_encode_sensor_frames(&sample, frames));
    sample.valid_channels = SENSOR_ALL_CHANNELS_MASK | 0x40U;
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       can_encode_sensor_frames(&sample, frames));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       can_encode_sensor_frames(NULL, frames));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       can_encode_sensor_frames(&sample, NULL));
    return 0;
}

static int test_lockout_codec_accepts_documented_types_only(void) {
    can_frame_t frame;

    for (uint8_t type = 0U; type <= 2U; ++type) {
        TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, can_encode_lockout(type, &frame));
        TEST_ASSERT_EQ_INT(0x400U, frame.id);
        TEST_ASSERT_EQ_INT(8U, frame.dlc);
        TEST_ASSERT_EQ_INT(0, frame.extended);
        TEST_ASSERT_EQ_INT(type, frame.data[0]);
        for (size_t index = 1U; index < sizeof(frame.data); ++index) {
            TEST_ASSERT_EQ_INT(0, frame.data[index]);
        }
    }
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT, can_encode_lockout(3U, &frame));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT, can_encode_lockout(0U, NULL));
    return 0;
}

static int test_file_sink_writes_exact_trace_lines(void) {
    static const char path[] = "test-output/can-trace.log";
    static const char expected[] =
        "sequence=7 id=0x300 dlc=8 data=007BFE387FFF0000\n"
        "sequence=7 id=0x301 dlc=8 data=80000000002A0000\n";
    can_sink_t sink;
    can_frame_t frames[2];
    sensor_sample_t sample = {0};
    FILE *trace;
    char actual[sizeof(expected)];
    size_t bytes_read;

    sample.values[0] = 123;
    sample.values[1] = -456;
    sample.values[2] = 32767;
    sample.values[3] = -32768;
    sample.values[4] = 0;
    sample.values[5] = 42;
    sample.valid_channels = SENSOR_ALL_CHANNELS_MASK;
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       demo_fs_create_directories("test-output"));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, can_encode_sensor_frames(&sample, frames));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, can_sink_initialize(&sink));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, can_sink_open(&sink, path));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, can_sink_send(&sink, 7U, &frames[0]));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, can_sink_send(&sink, 7U, &frames[1]));
    trace = demo_fs_fopen_utf8(path, "r");
    TEST_ASSERT_TRUE(trace != NULL);
    bytes_read = fread(actual, 1U, sizeof(actual) - 1U, trace);
    TEST_ASSERT_EQ_INT(sizeof(expected) - 1U, bytes_read);
    actual[bytes_read] = '\0';
    TEST_ASSERT_EQ_STR(expected, actual);
    TEST_ASSERT_EQ_INT(0, fclose(trace));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, can_sink_close(&sink));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, demo_fs_remove_file_utf8(path));
    return 0;
}

static int test_file_sink_checks_lifecycle_and_arguments(void) {
    static const char path[] = "test-output/can-lifecycle.log";
    can_sink_t sink;
    can_frame_t frame = {0};

    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       demo_fs_create_directories("test-output"));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT, can_sink_initialize(NULL));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT, can_sink_open(NULL, path));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, can_sink_initialize(&sink));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT, can_sink_open(&sink, NULL));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_DISABLED, can_sink_send(&sink, 0U, &frame));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT, can_sink_send(NULL, 0U, &frame));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT, can_sink_send(&sink, 0U, NULL));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_DISABLED, can_sink_close(&sink));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, can_sink_open(&sink, path));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT, can_sink_open(&sink, path));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, can_sink_send(&sink, 0U, &frame));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, can_sink_close(&sink));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_DISABLED, can_sink_send(&sink, 0U, &frame));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_DISABLED, can_sink_close(&sink));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, demo_fs_remove_file_utf8(path));
    return 0;
}

int main(void) {
    TEST_RUN(test_sensor_frames_have_exact_big_endian_bytes);
    TEST_RUN(test_sensor_frames_reject_incomplete_samples);
    TEST_RUN(test_lockout_codec_accepts_documented_types_only);
    TEST_RUN(test_file_sink_writes_exact_trace_lines);
    TEST_RUN(test_file_sink_checks_lifecycle_and_arguments);
    TEST_RUN(test_trace_reopen_preserves_existing_utf8_file);
    return 0;
}
