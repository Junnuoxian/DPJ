#ifndef DEMO_STORAGE_H
#define DEMO_STORAGE_H

#include <stdint.h>
#include <stdio.h>

#include "app_config.h"
#include "demo_status.h"
#include "sensor_sample.h"

typedef struct storage_cursor {
    uint32_t sequence;
    uint32_t line_crc32;
} storage_cursor_t;

typedef struct storage_context {
    char root[DEMO_PATH_MAX];
    FILE *sample_file;
    char open_date[9];
    uint32_t append_since_flush;
    uint64_t min_free_bytes;
} storage_context_t;

demo_status_t storage_open(storage_context_t *context, const char *root,
                           uint64_t min_free_bytes);
demo_status_t storage_append(storage_context_t *context,
                             const sensor_sample_t *sample);
demo_status_t storage_mark_uploaded(storage_context_t *context,
                                    uint32_t sequence,
                                    uint32_t line_crc32);
demo_status_t storage_load_cursor(const storage_context_t *context,
                                  storage_cursor_t *cursor);
demo_status_t storage_enforce_space(storage_context_t *context);
demo_status_t storage_find_oldest_date(const storage_context_t *context,
                                       char output[9]);
demo_status_t storage_close(storage_context_t *context);

#endif
