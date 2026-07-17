#include "sample_json.h"

#include <inttypes.h>
#include <stdio.h>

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
