#include "mqtt_codec.h"

#include <stdio.h>

#include "sample_json.h"

static int mqtt_identity_is_valid(const char *identity) {
    const unsigned char *character = (const unsigned char *)identity;

    if (*character == '\0') return 0;
    while (*character != '\0') {
        if (*character < 0x20U || *character == 0x7FU ||
            *character == (unsigned char)'/' ||
            *character == (unsigned char)'+' ||
            *character == (unsigned char)'#' ||
            *character == (unsigned char)'"' ||
            *character == (unsigned char)'\\') {
            return 0;
        }
        character++;
    }
    return 1;
}

demo_status_t mqtt_build_topic(const char *model, const char *serial,
                               char *output, size_t capacity) {
    int result;

    if (model == NULL || serial == NULL || output == NULL) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    if (!mqtt_identity_is_valid(model) || !mqtt_identity_is_valid(serial)) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    if (capacity == 0U) return DEMO_STATUS_CAPACITY_ERROR;

    result = snprintf(output, capacity, "/system/device/%s/%s/adc/post/bin",
                      model, serial);
    if (result < 0) {
        output[0] = '\0';
        return DEMO_STATUS_FORMAT_ERROR;
    }
    if ((size_t)result >= capacity) {
        output[0] = '\0';
        return DEMO_STATUS_CAPACITY_ERROR;
    }
    return DEMO_STATUS_OK;
}

demo_status_t mqtt_build_payload(const sensor_sample_t *sample,
                                 char *output, size_t capacity,
                                 size_t *written) {
    return sample_json_encode(sample, output, capacity, written);
}
