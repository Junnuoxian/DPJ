#ifndef DEMO_CAN_SINK_H
#define DEMO_CAN_SINK_H

#include <stdint.h>
#include <stdio.h>

#include "can_codec.h"
#include "demo_status.h"

typedef struct can_sink {
    FILE *stream;
    uint32_t pending_sequence;
    uint8_t frames_in_sample;
} can_sink_t;

/*
 * Initialize a previously uninitialized sink exactly once before calling
 * can_sink_open, can_sink_send, or can_sink_close. This is not a reset API;
 * never call it while the sink has an open stream.
 */
demo_status_t can_sink_initialize(can_sink_t *sink);
demo_status_t can_sink_open(can_sink_t *sink, const char *path);
demo_status_t can_sink_send(can_sink_t *sink, uint32_t sequence,
                            const can_frame_t *frame);
demo_status_t can_sink_close(can_sink_t *sink);

#endif
