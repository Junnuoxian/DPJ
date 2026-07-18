#include "can_sink.h"

#include <inttypes.h>
#include <string.h>

#include "fs_io.h"

static demo_status_t can_sink_flush(can_sink_t *sink) {
    if (demo_fs_flush_durable(sink->stream) != DEMO_STATUS_OK ||
        ferror(sink->stream) != 0) {
        return DEMO_STATUS_IO_ERROR;
    }
    sink->frames_in_sample = 0U;
    return DEMO_STATUS_OK;
}

demo_status_t can_sink_initialize(can_sink_t *sink) {
    if (sink == NULL) return DEMO_STATUS_INVALID_ARGUMENT;
    memset(sink, 0, sizeof(*sink));
    return DEMO_STATUS_OK;
}

demo_status_t can_sink_open(can_sink_t *sink, const char *path) {
    if (sink == NULL || path == NULL || path[0] == '\0') {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    if (sink->stream != NULL) return DEMO_STATUS_INVALID_ARGUMENT;

    sink->stream = demo_fs_fopen_utf8(path, "ab");
    if (sink->stream == NULL) return DEMO_STATUS_IO_ERROR;
    sink->pending_sequence = 0U;
    sink->frames_in_sample = 0U;
    return DEMO_STATUS_OK;
}

demo_status_t can_sink_send(can_sink_t *sink, uint32_t sequence,
                            const can_frame_t *frame) {
    int written;

    if (sink == NULL || frame == NULL) return DEMO_STATUS_INVALID_ARGUMENT;
    if (sink->stream == NULL) return DEMO_STATUS_DISABLED;
    if (sink->frames_in_sample != 0U && sequence != sink->pending_sequence) {
        demo_status_t status = can_sink_flush(sink);

        if (status != DEMO_STATUS_OK) return status;
    }
    written = fprintf(sink->stream,
                      "sequence=%" PRIu32 " id=0x%03" PRIX32
                      " dlc=%" PRIu8 " data=%02" PRIX8 "%02" PRIX8
                      "%02" PRIX8 "%02" PRIX8 "%02" PRIX8 "%02" PRIX8
                      "%02" PRIX8 "%02" PRIX8 "\n",
                      sequence, frame->id, frame->dlc,
                      frame->data[0], frame->data[1], frame->data[2],
                      frame->data[3], frame->data[4], frame->data[5],
                      frame->data[6], frame->data[7]);
    if (written < 0 || ferror(sink->stream) != 0) return DEMO_STATUS_IO_ERROR;

    sink->pending_sequence = sequence;
    sink->frames_in_sample++;
    if (sink->frames_in_sample == 2U) return can_sink_flush(sink);
    return DEMO_STATUS_OK;
}

demo_status_t can_sink_close(can_sink_t *sink) {
    int flush_status;
    int close_status;

    if (sink == NULL) return DEMO_STATUS_INVALID_ARGUMENT;
    if (sink->stream == NULL) return DEMO_STATUS_DISABLED;
    flush_status = demo_fs_flush_durable(sink->stream) == DEMO_STATUS_OK
                       ? 0 : -1;
    close_status = fclose(sink->stream);
    sink->stream = NULL;
    sink->frames_in_sample = 0U;
    if (flush_status != 0 || close_status != 0) return DEMO_STATUS_IO_ERROR;
    return DEMO_STATUS_OK;
}
