#ifndef APP_RUNTIME_H
#define APP_RUNTIME_H

#include <stdint.h>

#include "adc.h"
#include "app_config.h"
#include "can_sink.h"
#include "demo_status.h"
#include "mqtt_sink.h"
#include "storage.h"

#define APP_RUNTIME_TOPIC_MAX 128U
#define APP_RUNTIME_MAX_CYCLES 100000U

typedef struct app_runtime_stats {
    uint64_t acquired;
    uint64_t stored;
    uint64_t mqtt_published;
    uint64_t can_frames_sent;
    uint64_t storage_errors;
    uint64_t mqtt_errors;
    uint64_t can_errors;
} app_runtime_stats_t;

typedef demo_status_t (*app_runtime_storage_append_fn)(
    void *context, storage_context_t *storage, const sensor_sample_t *sample);
typedef demo_status_t (*app_runtime_mqtt_publish_sample_fn)(
    void *context, mqtt_sink_t *mqtt, const char *topic, uint8_t qos,
    const sensor_sample_t *sample);
typedef demo_status_t (*app_runtime_can_send_fn)(
    void *context, can_sink_t *can, uint32_t sequence,
    const can_frame_t *frame);

typedef struct app_runtime_output_operations {
    void *context;
    app_runtime_storage_append_fn storage_append;
    app_runtime_mqtt_publish_sample_fn mqtt_publish_sample;
    app_runtime_can_send_fn can_send;
} app_runtime_output_operations_t;

typedef int64_t (*app_runtime_clock_fn)(void *context);

typedef struct app_runtime {
    adc_source_t adc;
    storage_context_t storage;
    mqtt_sink_t mqtt;
    can_sink_t can;
    char topic[APP_RUNTIME_TOPIC_MAX];
    uint32_t sample_interval_ms;
    uint8_t mqtt_qos;
    int opened;
    app_runtime_output_operations_t outputs;
    app_runtime_stats_t stats;
} app_runtime_t;

/* Initialize every runtime with this value before its first open or close. */
#define APP_RUNTIME_INITIALIZER {0}

demo_status_t app_runtime_open(app_runtime_t *runtime,
                               const app_config_t *config);
demo_status_t app_runtime_set_output_operations(
    app_runtime_t *runtime,
    const app_runtime_output_operations_t *operations);
demo_status_t app_runtime_process_one(app_runtime_t *runtime, int64_t now_ms);
demo_status_t app_runtime_run_cycles(app_runtime_t *runtime, uint32_t cycles,
                                     app_runtime_clock_fn clock,
                                     void *clock_context);
demo_status_t app_runtime_close(app_runtime_t *runtime);

#endif
