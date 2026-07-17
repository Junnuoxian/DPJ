#include "app_runtime.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "can_codec.h"
#include "mqtt_codec.h"
#include "time_utils.h"

#define APP_RUNTIME_PATH_MAX (DEMO_PATH_MAX + 32U)

static demo_status_t default_storage_append(void *context,
                                            storage_context_t *storage,
                                            const sensor_sample_t *sample) {
    (void)context;
    return storage_append(storage, sample);
}

static demo_status_t default_mqtt_publish_sample(
    void *context, mqtt_sink_t *mqtt, const char *topic, uint8_t qos,
    const sensor_sample_t *sample) {
    (void)context;
    return mqtt_sink_publish_sample(mqtt, topic, qos, sample);
}

static demo_status_t default_can_send(void *context, can_sink_t *can,
                                      uint32_t sequence,
                                      const can_frame_t *frame) {
    (void)context;
    return can_sink_send(can, sequence, frame);
}

static void set_default_outputs(app_runtime_t *runtime) {
    runtime->outputs.context = NULL;
    runtime->outputs.storage_append = default_storage_append;
    runtime->outputs.mqtt_publish_sample = default_mqtt_publish_sample;
    runtime->outputs.can_send = default_can_send;
}

static demo_status_t build_output_path(const char *root, const char *name,
                                       char *output, size_t capacity) {
    int length;

    if (root == NULL || name == NULL || output == NULL || capacity == 0U) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    length = snprintf(output, capacity, "%s/%s", root, name);
    if (length < 0) return DEMO_STATUS_FORMAT_ERROR;
    return (size_t)length >= capacity
               ? DEMO_STATUS_CAPACITY_ERROR : DEMO_STATUS_OK;
}

demo_status_t app_runtime_open(app_runtime_t *runtime,
                               const app_config_t *config) {
    mqtt_sink_t initialized_mqtt = MQTT_SINK_INITIALIZER;
    char mqtt_path[APP_RUNTIME_PATH_MAX];
    char can_path[APP_RUNTIME_PATH_MAX];
    char error[128];
    demo_status_t status;

    if (runtime == NULL || config == NULL) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    if (runtime->opened != 0) return DEMO_STATUS_INVALID_ARGUMENT;
    memset(runtime, 0, sizeof(*runtime));
    runtime->mqtt = initialized_mqtt;
    status = can_sink_initialize(&runtime->can);
    if (status != DEMO_STATUS_OK) return status;
    set_default_outputs(runtime);

    status = app_config_validate(config, error, sizeof(error));
    if (status != DEMO_STATUS_OK) return status;
    status = mqtt_build_topic(config->model, config->serial_number,
                              runtime->topic, sizeof(runtime->topic));
    if (status != DEMO_STATUS_OK) return status;
    status = build_output_path(config->storage_root, "mqtt-outbox.jsonl",
                               mqtt_path, sizeof(mqtt_path));
    if (status == DEMO_STATUS_OK) {
        status = build_output_path(config->storage_root, "can-trace.log",
                                   can_path, sizeof(can_path));
    }
    if (status != DEMO_STATUS_OK) return status;

    status = adc_mock_initialize(&runtime->adc, config->mock_seed);
    if (status != DEMO_STATUS_OK) return status;
    status = storage_open(&runtime->storage, config->storage_root,
                          config->storage_min_free_bytes);
    if (status != DEMO_STATUS_OK) {
        adc_source_close(&runtime->adc);
        return status;
    }
    status = mqtt_sink_file_open(&runtime->mqtt, mqtt_path);
    if (status != DEMO_STATUS_OK) {
        (void)storage_close(&runtime->storage);
        adc_source_close(&runtime->adc);
        return status;
    }
    status = can_sink_open(&runtime->can, can_path);
    if (status != DEMO_STATUS_OK) {
        mqtt_sink_close(&runtime->mqtt);
        (void)storage_close(&runtime->storage);
        adc_source_close(&runtime->adc);
        return status;
    }

    runtime->sample_interval_ms = config->sample_interval_ms;
    runtime->mqtt_qos = config->mqtt_qos;
    runtime->opened = 1;
    return DEMO_STATUS_OK;
}

demo_status_t app_runtime_set_output_operations(
    app_runtime_t *runtime,
    const app_runtime_output_operations_t *operations) {
    if (runtime == NULL || runtime->opened == 0 || operations == NULL ||
        operations->storage_append == NULL ||
        operations->mqtt_publish_sample == NULL ||
        operations->can_send == NULL) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    runtime->outputs = *operations;
    return DEMO_STATUS_OK;
}

demo_status_t app_runtime_process_one(app_runtime_t *runtime, int64_t now_ms) {
    sensor_sample_t sample;
    can_frame_t frames[2];
    demo_status_t status;

    if (runtime == NULL) return DEMO_STATUS_INVALID_ARGUMENT;
    if (runtime->opened == 0) return DEMO_STATUS_DISABLED;

    status = adc_source_read(&runtime->adc, now_ms, &sample);
    if (status != DEMO_STATUS_OK) return status;
    runtime->stats.acquired++;

    status = runtime->outputs.storage_append(runtime->outputs.context,
                                             &runtime->storage, &sample);
    if (status != DEMO_STATUS_OK) {
        runtime->stats.storage_errors++;
        return status;
    }
    runtime->stats.stored++;

    status = runtime->outputs.mqtt_publish_sample(
        runtime->outputs.context, &runtime->mqtt, runtime->topic,
        runtime->mqtt_qos, &sample);
    if (status == DEMO_STATUS_OK) {
        runtime->stats.mqtt_published++;
    } else {
        runtime->stats.mqtt_errors++;
    }

    status = can_encode_sensor_frames(&sample, frames);
    if (status == DEMO_STATUS_OK) {
        for (size_t index = 0U; index < 2U; ++index) {
            status = runtime->outputs.can_send(
                runtime->outputs.context, &runtime->can, sample.sequence,
                &frames[index]);
            if (status == DEMO_STATUS_OK) {
                runtime->stats.can_frames_sent++;
            } else {
                runtime->stats.can_errors++;
            }
        }
    } else {
        runtime->stats.can_errors++;
    }
    return DEMO_STATUS_OK;
}

demo_status_t app_runtime_run_cycles(app_runtime_t *runtime, uint32_t cycles,
                                     app_runtime_clock_fn clock,
                                     void *clock_context) {
    int64_t first_ms;

    if (runtime == NULL || runtime->opened == 0 || cycles < 1U ||
        cycles > APP_RUNTIME_MAX_CYCLES) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    first_ms = clock == NULL ? demo_time_now_ms() : 0;
    for (uint32_t index = 0U; index < cycles; ++index) {
        int64_t now_ms = clock == NULL
                             ? first_ms + (int64_t)index *
                                              (int64_t)runtime->sample_interval_ms
                             : clock(clock_context);
        demo_status_t status = app_runtime_process_one(runtime, now_ms);

        if (status != DEMO_STATUS_OK) return status;
    }
    return DEMO_STATUS_OK;
}

demo_status_t app_runtime_close(app_runtime_t *runtime) {
    demo_status_t result = DEMO_STATUS_OK;
    demo_status_t status;

    if (runtime == NULL) return DEMO_STATUS_INVALID_ARGUMENT;
    if (runtime->opened == 0) return DEMO_STATUS_OK;

    status = can_sink_close(&runtime->can);
    if (status != DEMO_STATUS_OK) result = status;
    mqtt_sink_close(&runtime->mqtt);
    status = storage_close(&runtime->storage);
    if (status != DEMO_STATUS_OK && result == DEMO_STATUS_OK) result = status;
    adc_source_close(&runtime->adc);
    runtime->opened = 0;
    return result;
}
