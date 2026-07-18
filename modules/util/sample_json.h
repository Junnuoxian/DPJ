#ifndef SAMPLE_JSON_H
#define SAMPLE_JSON_H

#include <stddef.h>

#include "demo_status.h"
#include "sensor_sample.h"

demo_status_t sample_json_encode(const sensor_sample_t *sample,
                                 char *output, size_t capacity,
                                 size_t *written);
demo_status_t sample_json_decode(const char *json, size_t length,
                                 sensor_sample_t *sample);

#endif
