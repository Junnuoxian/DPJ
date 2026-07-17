#include "mqtt_sink.h"

#include <inttypes.h>

#include "mqtt_codec.h"

#define MQTT_SAMPLE_PAYLOAD_CAPACITY 256U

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

static demo_status_t write_text(FILE *file, const char *text) {
    if (fputs(text, file) == EOF || ferror(file) != 0) {
        return DEMO_STATUS_IO_ERROR;
    }
    return DEMO_STATUS_OK;
}

static demo_status_t write_sequence(FILE *file, uint32_t sequence) {
    if (fprintf(file, "%" PRIu32, sequence) < 0 || ferror(file) != 0) {
        return DEMO_STATUS_IO_ERROR;
    }
    return DEMO_STATUS_OK;
}

demo_status_t mqtt_sink_file_open(mqtt_sink_t *sink, const char *path) {
    if (sink == NULL || path == NULL || path[0] == '\0') {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    if (sink->file != NULL) return DEMO_STATUS_INVALID_ARGUMENT;

    sink->file = fopen(path, "wb");
    if (sink->file == NULL) return DEMO_STATUS_IO_ERROR;
    return DEMO_STATUS_OK;
}

static demo_status_t mqtt_sink_publish_payload(mqtt_sink_t *sink,
                                               const char *topic, uint8_t qos,
                                               const char *payload,
                                               uint32_t sequence) {
    demo_status_t status;

    if (sink == NULL || topic == NULL || payload == NULL ||
        topic[0] == '\0' || !topic_is_valid_for_publish(topic) ||
        payload[0] == '\0' || qos != 1U) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    if (sink->file == NULL) return DEMO_STATUS_DISABLED;

    status = write_text(sink->file, "{\"sequence\":");
    if (status != DEMO_STATUS_OK) return status;
    status = write_sequence(sink->file, sequence);
    if (status != DEMO_STATUS_OK) return status;
    status = write_text(sink->file, ",\"qos\":1,\"topic\":\"");
    if (status != DEMO_STATUS_OK) return status;
    status = write_text(sink->file, topic);
    if (status != DEMO_STATUS_OK) return status;
    status = write_text(sink->file, "\",\"payload\":");
    if (status != DEMO_STATUS_OK) return status;
    status = write_text(sink->file, payload);
    if (status != DEMO_STATUS_OK) return status;
    status = write_text(sink->file, "}\n");
    if (status != DEMO_STATUS_OK) return status;
    if (fflush(sink->file) != 0 || ferror(sink->file) != 0) {
        return DEMO_STATUS_IO_ERROR;
    }
    sink->published_messages++;
    return DEMO_STATUS_OK;
}

demo_status_t mqtt_sink_publish_sample(mqtt_sink_t *sink, const char *topic,
                                       uint8_t qos,
                                       const sensor_sample_t *sample) {
    char payload[MQTT_SAMPLE_PAYLOAD_CAPACITY];
    demo_status_t status = mqtt_build_payload(sample, payload, sizeof(payload),
                                              &(size_t){0U});

    if (status != DEMO_STATUS_OK) return status;
    return mqtt_sink_publish_payload(sink, topic, qos, payload,
                                     sample->sequence);
}

void mqtt_sink_close(mqtt_sink_t *sink) {
    if (sink == NULL || sink->file == NULL) return;

    (void)fclose(sink->file);
    sink->file = NULL;
}
