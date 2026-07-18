#ifndef DEMO_MQTT_SINK_H
#define DEMO_MQTT_SINK_H

#include <stdint.h>
#include <stdio.h>

#include "demo_status.h"
#include "sensor_sample.h"

typedef struct mqtt_sink {
    FILE *file;
    uint64_t published_messages;
} mqtt_sink_t;

/*
 * A sink must be initialized with MQTT_SINK_INITIALIZER before its first
 * open, publish, or close call. The initializer makes close safe before open
 * and makes publish return DEMO_STATUS_DISABLED before open. Do not use an
 * uninitialized mqtt_sink_t or reinitialize one while its file is open.
 */
#define MQTT_SINK_INITIALIZER { NULL, 0U }

demo_status_t mqtt_sink_file_open(mqtt_sink_t *sink, const char *path);
demo_status_t mqtt_sink_publish_sample(mqtt_sink_t *sink, const char *topic,
                                       uint8_t qos,
                                       const sensor_sample_t *sample);
demo_status_t mqtt_sink_close(mqtt_sink_t *sink);

#endif
