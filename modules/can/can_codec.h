#ifndef DEMO_CAN_CODEC_H
#define DEMO_CAN_CODEC_H

#include <stdint.h>

#include "demo_status.h"
#include "sensor_sample.h"

typedef struct can_frame {
    uint32_t id;
    uint8_t dlc;
    uint8_t data[8];
    int extended;
} can_frame_t;

demo_status_t can_encode_sensor_frames(const sensor_sample_t *sample,
                                       can_frame_t frames[2]);
demo_status_t can_encode_lockout(uint8_t type, can_frame_t *frame);

#endif
