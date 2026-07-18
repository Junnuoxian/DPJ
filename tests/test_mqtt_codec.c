#include <stdio.h>
#include <string.h>

#include "demo_status.h"
#include "fs_io.h"
#include "fs_utils.h"
#include "mqtt_codec.h"
#include "mqtt_sink.h"
#include "sensor_sample.h"
#include "test_harness.h"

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

static int test_topic_is_exact_and_identity_is_safe(void) {
    static const char expected[] =
        "/system/device/QSYJC-B-06/SN001/adc/post/bin";
    static const char control_identity[] = "SN\n001";
    char topic[sizeof(expected)];

    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       mqtt_build_topic("QSYJC-B-06", "SN001", topic,
                                        sizeof(topic)));
    TEST_ASSERT_EQ_STR(expected, topic);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_CAPACITY_ERROR,
                       mqtt_build_topic("QSYJC-B-06", "SN001", topic,
                                        sizeof(topic) - 1U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_build_topic("", "SN001", topic, sizeof(topic)));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_build_topic("QSYJC-B-06", "", topic, sizeof(topic)));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_build_topic("Q/SYJC", "SN001", topic, sizeof(topic)));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_build_topic("Q+SYJC", "SN001", topic, sizeof(topic)));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_build_topic("Q#SYJC", "SN001", topic, sizeof(topic)));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_build_topic("Q\"SYJC", "SN001", topic, sizeof(topic)));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_build_topic("Q\\SYJC", "SN001", topic, sizeof(topic)));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_build_topic("QSYJC-B-06", control_identity, topic,
                                        sizeof(topic)));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_build_topic(NULL, "SN001", topic, sizeof(topic)));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_build_topic("QSYJC-B-06", NULL, topic, sizeof(topic)));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_build_topic("QSYJC-B-06", "SN001", NULL,
                                        sizeof(topic)));
    return 0;
}

static int test_payload_is_the_canonical_sample_json(void) {
    static const char expected[] =
        "{\"timestamp\":1735689600000,\"sequence\":42,\"validChannels\":63,"
        "\"values\":[123,-456,32767,-32768,0,42],\"quality\":0}";
    sensor_sample_t sample = canonical_sample();
    char payload[sizeof(expected)];
    size_t written = 999U;

    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       mqtt_build_payload(&sample, payload, sizeof(payload), &written));
    TEST_ASSERT_EQ_STR(expected, payload);
    TEST_ASSERT_EQ_INT(strlen(expected), written);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_CAPACITY_ERROR,
                       mqtt_build_payload(&sample, payload, sizeof(payload) - 1U,
                                          &written));
    TEST_ASSERT_EQ_INT(0U, written);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_build_payload(NULL, payload, sizeof(payload), &written));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_build_payload(&sample, NULL, sizeof(payload), &written));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_build_payload(&sample, payload, sizeof(payload), NULL));
    return 0;
}

static int test_outbox_writes_an_exact_flushed_qos1_line(void) {
    static const char path[] = "test-output/mqtt-outbox.jsonl";
    static const char topic[] = "/system/device/QSYJC-B-06/SN001/adc/post/bin";
    static const char expected[] =
        "{\"sequence\":42,\"qos\":1,\"topic\":\"/system/device/QSYJC-B-06/SN001/adc/post/bin\","
        "\"payload\":{\"timestamp\":1735689600000,\"sequence\":42,\"validChannels\":63,"
        "\"values\":[123,-456,32767,-32768,0,42],\"quality\":0}}\n";
    mqtt_sink_t sink = MQTT_SINK_INITIALIZER;
    sensor_sample_t sample = canonical_sample();
    char actual[sizeof(expected)];

    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       demo_fs_create_directories("test-output"));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_DISABLED,
                       mqtt_sink_publish_sample(&sink, topic, 1U, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, mqtt_sink_file_open(&sink, path));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_sink_file_open(&sink, path));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_sink_publish_sample(&sink, topic, 0U, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_sink_publish_sample(&sink, topic, 2U, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_sink_publish_sample(&sink, "", 1U, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_sink_publish_sample(&sink, "bad\"topic", 1U, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_sink_publish_sample(&sink, "bad/+", 1U, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_sink_publish_sample(&sink, "bad/#", 1U, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_sink_publish_sample(&sink, "bad\ntopic", 1U, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       mqtt_sink_publish_sample(&sink, topic, 1U, &sample));
    TEST_ASSERT_EQ_INT(1U, sink.published_messages);
    TEST_ASSERT_EQ_INT(0, read_text(path, actual, sizeof(actual)));
    TEST_ASSERT_EQ_STR(expected, actual);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, mqtt_sink_close(&sink));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_DISABLED,
                       mqtt_sink_publish_sample(&sink, topic, 1U, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, mqtt_sink_close(&sink));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, demo_fs_remove_file_utf8(path));
    return 0;
}

static int test_sink_lifecycle_requires_safe_initializer(void) {
    static const char path[] = "test-output/mqtt-lifecycle.jsonl";
    mqtt_sink_t sink = MQTT_SINK_INITIALIZER;
    sensor_sample_t sample = canonical_sample();

    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       demo_fs_create_directories("test-output"));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT, mqtt_sink_close(NULL));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT, mqtt_sink_file_open(NULL, path));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT, mqtt_sink_file_open(&sink, NULL));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_sink_publish_sample(NULL, "topic", 1U, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_sink_publish_sample(&sink, NULL, 1U, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_sink_publish_sample(&sink, "bad\\topic", 1U, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       mqtt_sink_publish_sample(&sink, "topic", 1U, NULL));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, mqtt_sink_close(&sink));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, mqtt_sink_file_open(&sink, path));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, mqtt_sink_close(&sink));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, demo_fs_remove_file_utf8(path));
    return 0;
}

static int test_outbox_reopen_preserves_existing_utf8_file(void) {
    static const char path[] = "test-output/mqtt-待发.jsonl";
    static const char topic[] = "/system/device/QSYJC-B-06/SN001/adc/post/bin";
    static const char sentinel[] = "{\"existing\":true}\n";
    mqtt_sink_t sink = MQTT_SINK_INITIALIZER;
    sensor_sample_t sample = canonical_sample();
    char contents[2048];
    FILE *file;

    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       demo_fs_create_directories("test-output"));
    file = demo_fs_fopen_utf8(path, "wb");
    TEST_ASSERT_TRUE(file != NULL);
    TEST_ASSERT_TRUE(fwrite(sentinel, 1U, sizeof(sentinel) - 1U, file) ==
                     sizeof(sentinel) - 1U);
    TEST_ASSERT_EQ_INT(0, fflush(file));
    TEST_ASSERT_EQ_INT(0, fclose(file));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, mqtt_sink_file_open(&sink, path));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       mqtt_sink_publish_sample(&sink, topic, 1U, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, mqtt_sink_close(&sink));
    sample.sequence = 43U;
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, mqtt_sink_file_open(&sink, path));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       mqtt_sink_publish_sample(&sink, topic, 1U, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, mqtt_sink_close(&sink));
    TEST_ASSERT_EQ_INT(0, read_text(path, contents, sizeof(contents)));
    TEST_ASSERT_TRUE(strncmp(contents, sentinel, sizeof(sentinel) - 1U) == 0);
    TEST_ASSERT_TRUE(strstr(contents, "\"sequence\":42") != NULL);
    TEST_ASSERT_TRUE(strstr(contents, "\"sequence\":43") != NULL);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, demo_fs_remove_file_utf8(path));
    return 0;
}

int main(void) {
    TEST_RUN(test_topic_is_exact_and_identity_is_safe);
    TEST_RUN(test_payload_is_the_canonical_sample_json);
    TEST_RUN(test_outbox_writes_an_exact_flushed_qos1_line);
    TEST_RUN(test_sink_lifecycle_requires_safe_initializer);
    TEST_RUN(test_outbox_reopen_preserves_existing_utf8_file);
    return 0;
}
