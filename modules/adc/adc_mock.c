#include <stddef.h>

#include "adc.h"

static uint32_t next_random(uint32_t *state) {
    uint32_t value = *state;

    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    *state = value;
    return value;
}

demo_status_t adc_mock_initialize(adc_source_t *source, uint32_t seed) {
    return adc_mock_initialize_at(source, seed, 0U);
}

demo_status_t adc_mock_initialize_at(adc_source_t *source, uint32_t seed,
                                     uint32_t next_sequence_value) {
    if (source == NULL || seed == 0U) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }

    source->random_state = seed;
    source->next_sequence = next_sequence_value;
    source->initialized = 1;
    return DEMO_STATUS_OK;
}

demo_status_t adc_source_read(adc_source_t *source, int64_t timestamp_ms,
                              sensor_sample_t *sample) {
    static const int16_t centers[SENSOR_CHANNEL_COUNT] = {100, 200, 300, 400, 500, 600};

    if (source == NULL || sample == NULL) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    if (source->initialized == 0) {
        return DEMO_STATUS_DISABLED;
    }

    sample->sequence = source->next_sequence++;
    sample->timestamp_ms = timestamp_ms;
    for (size_t i = 0U; i < SENSOR_CHANNEL_COUNT; ++i) {
        int32_t offset = (int32_t)(next_random(&source->random_state) % 41U) - 20;

        sample->values[i] = (int16_t)(centers[i] + offset);
    }
    sample->valid_channels = SENSOR_ALL_CHANNELS_MASK;
    sample->quality = 0U;
    return DEMO_STATUS_OK;
}

void adc_source_close(adc_source_t *source) {
    if (source != NULL) {
        source->initialized = 0;
    }
}
