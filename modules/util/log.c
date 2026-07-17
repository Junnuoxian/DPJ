#include "log.h"

demo_status_t demo_log_line(FILE *stream, const char *level, const char *message) {
    if (stream == NULL || level == NULL || message == NULL) return DEMO_STATUS_INVALID_ARGUMENT;
    if (fprintf(stream, "%s: %s\n", level, message) < 0 || fflush(stream) != 0) {
        return DEMO_STATUS_IO_ERROR;
    }
    return DEMO_STATUS_OK;
}
