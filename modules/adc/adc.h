#ifndef ADC_H
#define ADC_H

#include <stdint.h>

#include "demo_status.h"
#include "sensor_sample.h"

typedef struct adc_source {
    uint32_t random_state;
    uint32_t next_sequence;
    int initialized;
} adc_source_t;

demo_status_t adc_mock_initialize(adc_source_t *source, uint32_t seed);
demo_status_t adc_mock_initialize_at(adc_source_t *source, uint32_t seed,
                                     uint32_t next_sequence);
demo_status_t adc_source_read(adc_source_t *source, int64_t timestamp_ms,
                              sensor_sample_t *sample);
void adc_source_close(adc_source_t *source);

#endif
