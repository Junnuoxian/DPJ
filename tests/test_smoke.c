#include "demo_status.h"
#include "sensor_sample.h"
#include "test_harness.h"
static int test_public_contract(void) {
    sensor_sample_t sample = {0};
    TEST_ASSERT_EQ_INT(6, SENSOR_CHANNEL_COUNT);
    TEST_ASSERT_EQ_INT(0x3F, SENSOR_ALL_CHANNELS_MASK);
    TEST_ASSERT_EQ_INT(0, DEMO_STATUS_OK);
    TEST_ASSERT_EQ_INT(1, DEMO_STATUS_DISABLED);
    TEST_ASSERT_EQ_INT(0, sample.sequence);
    return 0;
}
int main(void) {
    TEST_RUN(test_public_contract);
    return 0;
}
