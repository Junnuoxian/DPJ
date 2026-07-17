#include <stdint.h>
#include <string.h>

#include "adc.h"
#include "demo_status.h"
#include "sensor_sample.h"
#include "test_harness.h"

static int test_initialize_rejects_invalid_arguments(void) {
    adc_source_t source;
    sensor_sample_t sample;

    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       adc_mock_initialize(NULL, 1U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       adc_mock_initialize(&source, 0U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       adc_source_read(NULL, 0, &sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_INVALID_ARGUMENT,
                       adc_source_read(&source, 0, NULL));
    return 0;
}

static int test_first_read_sets_sample_metadata(void) {
    adc_source_t source;
    sensor_sample_t sample;

    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, adc_mock_initialize(&source, 123U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, adc_source_read(&source, 4567, &sample));
    TEST_ASSERT_EQ_INT(0, sample.sequence);
    TEST_ASSERT_EQ_INT(4567, sample.timestamp_ms);
    TEST_ASSERT_EQ_INT(SENSOR_ALL_CHANNELS_MASK, sample.valid_channels);
    TEST_ASSERT_EQ_INT(0, sample.quality);
    return 0;
}

static int test_equal_seeds_produce_equal_samples(void) {
    adc_source_t first;
    adc_source_t second;
    sensor_sample_t first_sample;
    sensor_sample_t second_sample;

    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, adc_mock_initialize(&first, 42U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, adc_mock_initialize(&second, 42U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, adc_source_read(&first, 1, &first_sample));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, adc_source_read(&second, 1, &second_sample));
    TEST_ASSERT_EQ_INT(first_sample.sequence, second_sample.sequence);
    TEST_ASSERT_EQ_INT(first_sample.timestamp_ms, second_sample.timestamp_ms);
    TEST_ASSERT_EQ_INT(first_sample.valid_channels, second_sample.valid_channels);
    TEST_ASSERT_EQ_INT(first_sample.quality, second_sample.quality);
    TEST_ASSERT_TRUE(memcmp(first_sample.values, second_sample.values,
                            sizeof(first_sample.values)) == 0);
    return 0;
}

static int test_second_read_advances_and_close_disables_source(void) {
    adc_source_t source;
    sensor_sample_t first;
    sensor_sample_t second;

    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, adc_mock_initialize(&source, 99U));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, adc_source_read(&source, 1, &first));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, adc_source_read(&source, 2, &second));
    TEST_ASSERT_EQ_INT(1, second.sequence);
    TEST_ASSERT_TRUE(memcmp(first.values, second.values, sizeof(first.values)) != 0);
    adc_source_close(&source);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_DISABLED, adc_source_read(&source, 3, &second));
    return 0;
}

int main(void) {
    TEST_RUN(test_initialize_rejects_invalid_arguments);
    TEST_RUN(test_first_read_sets_sample_metadata);
    TEST_RUN(test_equal_seeds_produce_equal_samples);
    TEST_RUN(test_second_read_advances_and_close_disables_source);
    return 0;
}
