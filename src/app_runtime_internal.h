#ifndef APP_RUNTIME_INTERNAL_H
#define APP_RUNTIME_INTERNAL_H

#include <stdint.h>
#include <stddef.h>

#include "adc.h"
#include "app_runtime.h"
#include "can_sink.h"
#include "mqtt_sink.h"
#include "storage.h"

#define APP_RUNTIME_TOPIC_MAX 128U

typedef demo_status_t (*app_runtime_storage_append_fn)(
    void *context, storage_context_t *storage, const sensor_sample_t *sample);
typedef demo_status_t (*app_runtime_mqtt_publish_sample_fn)(
    void *context, mqtt_sink_t *mqtt, const char *topic, uint8_t qos,
    const sensor_sample_t *sample);
typedef demo_status_t (*app_runtime_can_send_fn)(
    void *context, can_sink_t *can, uint32_t sequence,
    const can_frame_t *frame);
typedef int64_t (*app_runtime_now_ms_fn)(void *context);
typedef void (*app_runtime_sleep_ms_fn)(void *context, uint32_t milliseconds);

typedef struct app_runtime_ops {
    void *context;
    app_runtime_storage_append_fn storage_append;
    app_runtime_mqtt_publish_sample_fn mqtt_publish_sample;
    app_runtime_can_send_fn can_send;
    app_runtime_now_ms_fn wall_now_ms;
    app_runtime_now_ms_fn monotonic_now_ms;
    app_runtime_sleep_ms_fn sleep_ms;
} app_runtime_ops_t;

struct app_runtime_state {
    adc_source_t adc;
    storage_context_t storage;
    mqtt_sink_t mqtt;
    can_sink_t can;
    char topic[APP_RUNTIME_TOPIC_MAX];
    uint32_t sample_interval_ms;
    uint8_t mqtt_qos;
    int opened;
    app_runtime_ops_t ops;
    void (*free_state)(void *pointer);
};

typedef void *(*app_runtime_allocate_fn)(size_t size);
typedef void (*app_runtime_deallocate_fn)(void *pointer);

demo_status_t app_runtime_set_ops(app_runtime_t *runtime,
                                  const app_runtime_ops_t *ops);
demo_status_t app_runtime_open_with_allocator(
    app_runtime_t *runtime, const app_config_t *config,
    app_runtime_allocate_fn allocate_state,
    app_runtime_deallocate_fn free_state);

#endif
