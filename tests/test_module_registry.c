#include "demo_status.h"
#include "module_registry.h"
#include "test_harness.h"

#include <stddef.h>

static int test_registry_contains_ordered_disabled_modules(void) {
    static const char *const expected_names[] = {
        "daemon", "device-register", "heart-beat", "led", "lte",
        "ota", "rtc", "uart", "modbus"
    };
    const demo_module_t *const *modules;
    size_t count;
    size_t index;

    modules = module_registry_all(&count);
    TEST_ASSERT_TRUE(modules != NULL);
    TEST_ASSERT_EQ_INT(9, count);

    for (index = 0; index < count; ++index) {
        TEST_ASSERT_TRUE(modules[index] != NULL);
        TEST_ASSERT_EQ_STR(expected_names[index], modules[index]->name);
        TEST_ASSERT_TRUE(modules[index]->initialize != NULL);
        TEST_ASSERT_TRUE(modules[index]->start != NULL);
        TEST_ASSERT_TRUE(modules[index]->stop != NULL);
        TEST_ASSERT_TRUE(modules[index]->status != NULL);
        TEST_ASSERT_EQ_INT(DEMO_STATUS_DISABLED, modules[index]->initialize());
        TEST_ASSERT_EQ_INT(DEMO_STATUS_DISABLED, modules[index]->start());
        TEST_ASSERT_EQ_INT(DEMO_STATUS_DISABLED, modules[index]->stop());
        TEST_ASSERT_EQ_INT(DEMO_STATUS_DISABLED, modules[index]->status());
    }

    return 0;
}

int main(void) {
    TEST_RUN(test_registry_contains_ordered_disabled_modules);
    return 0;
}
