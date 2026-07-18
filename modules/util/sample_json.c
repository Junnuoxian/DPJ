#include "sample_json.h"

#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

demo_status_t sample_json_encode(const sensor_sample_t *sample,
                                 char *output, size_t capacity,
                                 size_t *written) {
    int result;

    if (sample == NULL || output == NULL || written == NULL) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    *written = 0U;
    if (capacity == 0U) {
        return DEMO_STATUS_CAPACITY_ERROR;
    }

    result = snprintf(output, capacity,
                      "{\"timestamp\":%" PRId64 ",\"sequence\":%" PRIu32
                      ",\"validChannels\":%u,\"values\":[%d,%d,%d,%d,%d,%d],"
                      "\"quality\":%u}",
                      sample->timestamp_ms, sample->sequence,
                      (unsigned int)sample->valid_channels,
                      (int)sample->values[0], (int)sample->values[1],
                      (int)sample->values[2], (int)sample->values[3],
                      (int)sample->values[4], (int)sample->values[5],
                      (unsigned int)sample->quality);
    if (result < 0) {
        output[0] = '\0';
        return DEMO_STATUS_FORMAT_ERROR;
    }
    if ((size_t)result >= capacity) {
        output[0] = '\0';
        return DEMO_STATUS_CAPACITY_ERROR;
    }
    *written = (size_t)result;
    return DEMO_STATUS_OK;
}

demo_status_t sample_json_decode(const char *json, size_t length,
                                 sensor_sample_t *sample) {
    char copy[256];
    char canonical[256];
    size_t canonical_length;
    int64_t timestamp;
    uint32_t sequence;
    unsigned int valid_channels;
    int values[SENSOR_CHANNEL_COUNT];
    unsigned int quality;
    int consumed = 0;
    int matched;

    if (json == NULL || sample == NULL) return DEMO_STATUS_INVALID_ARGUMENT;
    if (length == 0U || length >= sizeof(copy) ||
        memchr(json, '\0', length) != NULL) {
        return DEMO_STATUS_FORMAT_ERROR;
    }
    memcpy(copy, json, length);
    copy[length] = '\0';
    matched = sscanf(copy,
                     "{\"timestamp\":%" SCNd64
                     ",\"sequence\":%" SCNu32
                     ",\"validChannels\":%u,\"values\":[%d,%d,%d,%d,%d,%d],"
                     "\"quality\":%u}%n",
                     &timestamp, &sequence, &valid_channels,
                     &values[0], &values[1], &values[2], &values[3],
                     &values[4], &values[5], &quality, &consumed);
    if (matched != 10 || consumed < 0 || (size_t)consumed != length ||
        timestamp < 0 || valid_channels > UINT8_MAX || quality > UINT16_MAX) {
        return DEMO_STATUS_FORMAT_ERROR;
    }
    for (size_t index = 0U; index < SENSOR_CHANNEL_COUNT; ++index) {
        if (values[index] < INT16_MIN || values[index] > INT16_MAX) {
            return DEMO_STATUS_FORMAT_ERROR;
        }
    }
    memset(sample, 0, sizeof(*sample));
    sample->timestamp_ms = timestamp;
    sample->sequence = sequence;
    sample->valid_channels = (uint8_t)valid_channels;
    sample->quality = (uint16_t)quality;
    for (size_t index = 0U; index < SENSOR_CHANNEL_COUNT; ++index) {
        sample->values[index] = (int16_t)values[index];
    }
    if (sample_json_encode(sample, canonical, sizeof(canonical),
                           &canonical_length) != DEMO_STATUS_OK ||
        canonical_length != length || memcmp(canonical, json, length) != 0) {
        memset(sample, 0, sizeof(*sample));
        return DEMO_STATUS_FORMAT_ERROR;
    }
    return DEMO_STATUS_OK;
}
