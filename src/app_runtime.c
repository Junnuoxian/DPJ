#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "app_runtime_internal.h"

#include <errno.h>
#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#ifndef _WIN32
#include <time.h>
#else
#include <windows.h>
#endif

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

static int64_t default_now_ms(void *context) {
    (void)context;
    return demo_time_now_ms();
}

static void default_sleep_ms(void *context, uint32_t milliseconds) {
    (void)context;
#ifdef _WIN32
    Sleep(milliseconds);
#else
    struct timespec remaining;

    remaining.tv_sec = (time_t)(milliseconds / 1000U);
    remaining.tv_nsec = (long)(milliseconds % 1000U) * 1000000L;
    while (nanosleep(&remaining, &remaining) != 0 && errno == EINTR) {
    }
#endif
}

static app_runtime_state_t *runtime_state(app_runtime_t *runtime) {
    return (app_runtime_state_t *)(void *)runtime->private_state;
}

static void set_default_ops(app_runtime_state_t *state) {
    state->ops.context = NULL;
    state->ops.storage_append = default_storage_append;
    state->ops.mqtt_publish_sample = default_mqtt_publish_sample;
    state->ops.can_send = default_can_send;
    state->ops.now_ms = default_now_ms;
    state->ops.sleep_ms = default_sleep_ms;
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
    app_runtime_state_t *state;

    if (runtime == NULL || config == NULL) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    state = runtime_state(runtime);
    if (state->opened != 0) return DEMO_STATUS_INVALID_ARGUMENT;
    memset(runtime, 0, sizeof(*runtime));
    state = runtime_state(runtime);
    state->mqtt = initialized_mqtt;
    status = can_sink_initialize(&state->can);
    if (status != DEMO_STATUS_OK) return status;
    set_default_ops(state);

    status = app_config_validate(config, error, sizeof(error));
    if (status != DEMO_STATUS_OK) return status;
    status = mqtt_build_topic(config->model, config->serial_number,
                              state->topic, sizeof(state->topic));
    if (status != DEMO_STATUS_OK) return status;
    status = build_output_path(config->storage_root, "mqtt-outbox.jsonl",
                               mqtt_path, sizeof(mqtt_path));
    if (status == DEMO_STATUS_OK) {
        status = build_output_path(config->storage_root, "can-trace.log",
                                   can_path, sizeof(can_path));
    }
    if (status != DEMO_STATUS_OK) return status;

    status = adc_mock_initialize(&state->adc, config->mock_seed);
    if (status != DEMO_STATUS_OK) return status;
    status = storage_open(&state->storage, config->storage_root,
                          config->storage_min_free_bytes);
    if (status != DEMO_STATUS_OK) {
        adc_source_close(&state->adc);
        return status;
    }
    status = mqtt_sink_file_open(&state->mqtt, mqtt_path);
    if (status != DEMO_STATUS_OK) {
        (void)storage_close(&state->storage);
        adc_source_close(&state->adc);
        return status;
    }
    status = can_sink_open(&state->can, can_path);
    if (status != DEMO_STATUS_OK) {
        mqtt_sink_close(&state->mqtt);
        (void)storage_close(&state->storage);
        adc_source_close(&state->adc);
        return status;
    }

    state->sample_interval_ms = config->sample_interval_ms;
    state->mqtt_qos = config->mqtt_qos;
    state->opened = 1;
    return DEMO_STATUS_OK;
}

demo_status_t app_runtime_set_ops(app_runtime_t *runtime,
                                  const app_runtime_ops_t *ops) {
    app_runtime_state_t *state;

    if (runtime == NULL || ops == NULL) return DEMO_STATUS_INVALID_ARGUMENT;
    state = runtime_state(runtime);
    if (state->opened == 0 || ops->storage_append == NULL ||
        ops->mqtt_publish_sample == NULL || ops->can_send == NULL ||
        ops->now_ms == NULL || ops->sleep_ms == NULL) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    state->ops = *ops;
    return DEMO_STATUS_OK;
}

demo_status_t app_runtime_process_one(app_runtime_t *runtime, int64_t now_ms) {
    sensor_sample_t sample;
    can_frame_t frames[2];
    demo_status_t status;
    app_runtime_state_t *state;

    if (runtime == NULL) return DEMO_STATUS_INVALID_ARGUMENT;
    state = runtime_state(runtime);
    if (state->opened == 0) return DEMO_STATUS_DISABLED;

    status = adc_source_read(&state->adc, now_ms, &sample);
    if (status != DEMO_STATUS_OK) return status;
    runtime->stats.acquired++;

    status = state->ops.storage_append(state->ops.context,
                                       &state->storage, &sample);
    if (status != DEMO_STATUS_OK) {
        runtime->stats.storage_errors++;
        return status;
    }
    runtime->stats.stored++;

    status = state->ops.mqtt_publish_sample(
        state->ops.context, &state->mqtt, state->topic,
        state->mqtt_qos, &sample);
    if (status == DEMO_STATUS_OK) {
        runtime->stats.mqtt_published++;
    } else {
        runtime->stats.mqtt_errors++;
    }

    status = can_encode_sensor_frames(&sample, frames);
    if (status == DEMO_STATUS_OK) {
        for (size_t index = 0U; index < 2U; ++index) {
            status = state->ops.can_send(
                state->ops.context, &state->can, sample.sequence,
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

demo_status_t app_runtime_run_cycles(app_runtime_t *runtime, uint32_t cycles) {
    app_runtime_state_t *state;
    int64_t first_ms;
    uint64_t last_offset;

    if (runtime == NULL || cycles < 1U || cycles > APP_RUNTIME_MAX_CYCLES) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    state = runtime_state(runtime);
    if (state->opened == 0) return DEMO_STATUS_INVALID_ARGUMENT;
    first_ms = state->ops.now_ms(state->ops.context);
    last_offset = (uint64_t)(cycles - 1U) * state->sample_interval_ms;
    if (last_offset > (uint64_t)INT64_MAX ||
        first_ms > INT64_MAX - (int64_t)last_offset) {
        return DEMO_STATUS_CAPACITY_ERROR;
    }
    for (uint32_t index = 0U; index < cycles; ++index) {
        int64_t now_ms = first_ms +
                         (int64_t)((uint64_t)index * state->sample_interval_ms);
        demo_status_t status = app_runtime_process_one(runtime, now_ms);

        if (status != DEMO_STATUS_OK) return status;
        if (index + 1U < cycles) {
            state->ops.sleep_ms(state->ops.context, state->sample_interval_ms);
        }
    }
    return DEMO_STATUS_OK;
}

demo_status_t app_runtime_close(app_runtime_t *runtime) {
    demo_status_t result = DEMO_STATUS_OK;
    demo_status_t status;
    app_runtime_state_t *state;

    if (runtime == NULL) return DEMO_STATUS_INVALID_ARGUMENT;
    state = runtime_state(runtime);
    if (state->opened == 0) return DEMO_STATUS_OK;

    status = can_sink_close(&state->can);
    if (status != DEMO_STATUS_OK) result = status;
    mqtt_sink_close(&state->mqtt);
    status = storage_close(&state->storage);
    if (status != DEMO_STATUS_OK && result == DEMO_STATUS_OK) result = status;
    adc_source_close(&state->adc);
    state->opened = 0;
    return result;
}
