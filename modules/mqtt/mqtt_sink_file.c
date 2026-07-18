#include "mqtt_sink.h"

#include <inttypes.h>
#include <stdio.h>

#include "fs_io.h"
#include "mqtt_codec.h"

#define MQTT_SAMPLE_PAYLOAD_CAPACITY 256U
#define MQTT_OUTBOX_LINE_CAPACITY 640U

static int topic_is_valid_for_publish(const char *topic) {
    const unsigned char *character = (const unsigned char *)topic;

    while (*character != '\0') {
        if (*character < 0x20U || *character == 0x7FU ||
            *character == (unsigned char)'"' ||
            *character == (unsigned char)'\\' ||
            *character == (unsigned char)'+' ||
            *character == (unsigned char)'#') {
            return 0;
        }
        character++;
    }
    return 1;
}

demo_status_t mqtt_sink_file_open(mqtt_sink_t *sink, const char *path) {
    if (sink == NULL || path == NULL || path[0] == '\0') {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    if (sink->file != NULL) return DEMO_STATUS_INVALID_ARGUMENT;
    sink->file = demo_fs_fopen_utf8(path, "ab");
    return sink->file == NULL ? DEMO_STATUS_IO_ERROR : DEMO_STATUS_OK;
}

static demo_status_t mqtt_sink_publish_payload(mqtt_sink_t *sink,
                                               const char *topic, uint8_t qos,
                                               const char *payload,
                                               uint32_t sequence) {
    char line[MQTT_OUTBOX_LINE_CAPACITY];
    int length;

    if (sink == NULL || topic == NULL || payload == NULL ||
        topic[0] == '\0' || !topic_is_valid_for_publish(topic) ||
        payload[0] == '\0' || qos != 1U) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    if (sink->file == NULL) return DEMO_STATUS_DISABLED;
    length = snprintf(line, sizeof(line),
                      "{\"sequence\":%" PRIu32
                      ",\"qos\":1,\"topic\":\"%s\",\"payload\":%s}\n",
                      sequence, topic, payload);
    if (length < 0) return DEMO_STATUS_FORMAT_ERROR;
    if ((size_t)length >= sizeof(line)) return DEMO_STATUS_CAPACITY_ERROR;
    if (fwrite(line, 1U, (size_t)length, sink->file) != (size_t)length ||
        demo_fs_flush_durable(sink->file) != DEMO_STATUS_OK) {
        return DEMO_STATUS_IO_ERROR;
    }
    sink->published_messages++;
    return DEMO_STATUS_OK;
}

demo_status_t mqtt_sink_publish_sample(mqtt_sink_t *sink, const char *topic,
                                       uint8_t qos,
                                       const sensor_sample_t *sample) {
    char payload[MQTT_SAMPLE_PAYLOAD_CAPACITY];
    size_t written;
    demo_status_t status = mqtt_build_payload(sample, payload, sizeof(payload),
                                              &written);

    (void)written;
    if (status != DEMO_STATUS_OK) return status;
    return mqtt_sink_publish_payload(sink, topic, qos, payload,
                                     sample->sequence);
}

demo_status_t mqtt_sink_close(mqtt_sink_t *sink) {
    int flush_result;
    int close_result;

    if (sink == NULL) return DEMO_STATUS_INVALID_ARGUMENT;
    if (sink->file == NULL) return DEMO_STATUS_OK;
    flush_result = demo_fs_flush_durable(sink->file) == DEMO_STATUS_OK ? 0 : -1;
    close_result = fclose(sink->file);
    sink->file = NULL;
    return flush_result == 0 && close_result == 0
               ? DEMO_STATUS_OK : DEMO_STATUS_IO_ERROR;
}
