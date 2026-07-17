#ifndef SENSOR_SAMPLE_H
#define SENSOR_SAMPLE_H
#include <stdint.h>
#define SENSOR_CHANNEL_COUNT 6U
#define SENSOR_ALL_CHANNELS_MASK 0x3FU
typedef struct sensor_sample {
    int64_t timestamp_ms;
    uint32_t sequence;
    int16_t values[SENSOR_CHANNEL_COUNT];
    uint8_t valid_channels;
    uint16_t quality;
} sensor_sample_t;
#endif
