#ifndef DEMO_STORAGE_INTERNAL_H
#define DEMO_STORAGE_INTERNAL_H

#include "storage.h"

typedef struct storage_io_ops {
    void *context;
    size_t (*write_bytes)(void *context, FILE *file,
                          const void *data, size_t size);
    int (*flush_file)(void *context, FILE *file);
    demo_status_t (*free_bytes)(void *context, const char *path,
                                uint64_t *free_bytes);
} storage_io_ops_t;

demo_status_t storage_set_io_ops(storage_context_t *context,
                                 const storage_io_ops_t *ops);

#endif
