#ifndef APP_RUNTIME_H
#define APP_RUNTIME_H

#include <stddef.h>
#include <stdint.h>

#include "app_config.h"
#include "demo_status.h"

#define APP_RUNTIME_MAX_CYCLES 100000U
#define APP_RUNTIME_PRIVATE_SIZE 1024U

typedef struct app_runtime_stats {
    uint64_t acquired;
    uint64_t stored;
    uint64_t mqtt_published;
    uint64_t can_frames_sent;
    uint64_t storage_errors;
    uint64_t mqtt_errors;
    uint64_t can_errors;
} app_runtime_stats_t;

typedef struct app_runtime {
    _Alignas(max_align_t) unsigned char private_state[APP_RUNTIME_PRIVATE_SIZE];
    app_runtime_stats_t stats;
} app_runtime_t;

/* Initialize every runtime with this value before its first open or close. */
#define APP_RUNTIME_INITIALIZER {{0}, {0}}

demo_status_t app_runtime_open(app_runtime_t *runtime,
                               const app_config_t *config);
demo_status_t app_runtime_process_one(app_runtime_t *runtime, int64_t now_ms);
demo_status_t app_runtime_run_cycles(app_runtime_t *runtime, uint32_t cycles);
demo_status_t app_runtime_close(app_runtime_t *runtime);

#endif
