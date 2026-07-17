#ifndef DEMO_MQTT_CODEC_H
#define DEMO_MQTT_CODEC_H

#include <stddef.h>

#include "demo_status.h"
#include "sensor_sample.h"

demo_status_t mqtt_build_topic(const char *model, const char *serial,
                               char *output, size_t capacity);
demo_status_t mqtt_build_payload(const sensor_sample_t *sample,
                                 char *output, size_t capacity,
                                 size_t *written);

#endif
