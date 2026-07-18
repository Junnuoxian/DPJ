#ifndef DEMO_STORAGE_H
#define DEMO_STORAGE_H

#include <stdint.h>
#include <stdio.h>

#include "app_config.h"
#include "demo_status.h"
#include "sensor_sample.h"

typedef struct storage_cursor {
    char date[9];
    char file_name[32];
    uint64_t byte_offset;
    uint32_t sequence;
    uint32_t line_crc32;
} storage_cursor_t;

typedef struct storage_context {
    char root[DEMO_PATH_MAX];
    FILE *sample_file;
    char open_date[9];
    uint32_t append_since_flush;
    uint64_t min_free_bytes;
    uint32_t next_sequence;
    int has_samples;
    storage_cursor_t last_cursor;
    void *io_context;
    size_t (*write_bytes)(void *context, FILE *file,
                          const void *data, size_t size);
    int (*flush_file)(void *context, FILE *file);
    demo_status_t (*free_bytes)(void *context, const char *path,
                                uint64_t *free_bytes);
} storage_context_t;

demo_status_t storage_open(storage_context_t *context, const char *root,
                           uint64_t min_free_bytes);
demo_status_t storage_append(storage_context_t *context,
                             const sensor_sample_t *sample);
demo_status_t storage_load_cursor(const storage_context_t *context,
                                  storage_cursor_t *cursor);
demo_status_t storage_next_sequence(const storage_context_t *context,
                                    uint32_t *next_sequence);
demo_status_t storage_enforce_space(storage_context_t *context);
demo_status_t storage_find_oldest_date(const storage_context_t *context,
                                       char output[9]);
demo_status_t storage_close(storage_context_t *context);

#endif
