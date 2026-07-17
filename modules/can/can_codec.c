#include "can_codec.h"

#include <string.h>

#include "bytes_utils.h"

demo_status_t can_encode_sensor_frames(const sensor_sample_t *sample,
                                       can_frame_t frames[2]) {
    if (sample == NULL || frames == NULL ||
        sample->valid_channels != SENSOR_ALL_CHANNELS_MASK) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }

    memset(frames, 0, sizeof(can_frame_t) * 2U);
    frames[0].id = 0x300U;
    frames[0].dlc = 8U;
    demo_write_i16_be(&frames[0].data[0], sample->values[0]);
    demo_write_i16_be(&frames[0].data[2], sample->values[1]);
    demo_write_i16_be(&frames[0].data[4], sample->values[2]);
    frames[1].id = 0x301U;
    frames[1].dlc = 8U;
    demo_write_i16_be(&frames[1].data[0], sample->values[3]);
    demo_write_i16_be(&frames[1].data[2], sample->values[4]);
    demo_write_i16_be(&frames[1].data[4], sample->values[5]);
    return DEMO_STATUS_OK;
}

demo_status_t can_encode_lockout(uint8_t type, can_frame_t *frame) {
    if (frame == NULL || type > 2U) return DEMO_STATUS_INVALID_ARGUMENT;
    memset(frame, 0, sizeof(*frame));
    frame->id = 0x400U;
    frame->dlc = 8U;
    frame->data[0] = type;
    return DEMO_STATUS_OK;
}
