#include <stdio.h>
#include <string.h>

#include "app_config.h"
#include "device_info.h"
#include "device_settings.h"
#include "fs_io.h"
#include "fs_utils.h"
#include "test_harness.h"

static const char *const test_path = "test-output/test-config.ini";

static int write_config(const char *contents) {
    FILE *file;

    if (demo_fs_create_directories("test-output") != DEMO_STATUS_OK) {
        return 1;
    }
    file = demo_fs_fopen_utf8(test_path, "wb");
    if (file == NULL) {
        return 1;
    }
    if (fputs(contents, file) == EOF || fclose(file) != 0) {
        return 1;
    }
    return 0;
}

static int test_defaults_and_facades(void) {
    app_config_t config;

    app_config_defaults(&config);

    TEST_ASSERT_EQ_STR("QSYJC-B-06", config.model);
    TEST_ASSERT_EQ_STR("changeit", config.serial_number);
    TEST_ASSERT_EQ_STR("0.1.0", config.software_version);
    TEST_ASSERT_EQ_INT(20, config.sample_interval_ms);
    TEST_ASSERT_EQ_INT(10000, config.publish_interval_ms);
    TEST_ASSERT_EQ_STR("runtime-data", config.storage_root);
    TEST_ASSERT_EQ_INT(1, config.mqtt_qos);
    TEST_ASSERT_EQ_INT(250000, config.can_bitrate);
    TEST_ASSERT_EQ_STR("can0", config.can_interface);
    TEST_ASSERT_EQ_INT(20260717, config.mock_seed);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_config_validate(&config, NULL, 0U));
    TEST_ASSERT_TRUE(device_info_model(&config) == config.model);
    TEST_ASSERT_TRUE(device_info_serial_number(&config) == config.serial_number);
    TEST_ASSERT_TRUE(device_info_software_version(&config) == config.software_version);
    return 0;
}

static int test_loads_overrides_and_accepted_ini_syntax(void) {
    const char *contents =
        "# leading comment\n"
        "; another comment\n"
        "\n"
        "[device]\n"
        "model=QSYJC-C-01\n"
        "serial_number=SN001\n"
        "software_version=1.2.3\n"
        "[sampling]\n"
        "sample_interval_ms=25\n"
        "publish_interval_ms=250\n"
        "mock_seed=9\n"
        "[storage]\n"
        "storage_root=custom-data\n"
        "storage_min_free_bytes=42\n"
        "[mqtt]\n"
        "mqtt_broker=example.invalid\n"
        "mqtt_username=user\n"
        "mqtt_password=\n"
        "mqtt_qos=1\n"
        "[can]\n"
        "can_bitrate=500000\n"
        "can_interface=can1\n";
    app_config_t config;
    char error[128];

    TEST_ASSERT_EQ_INT(0, write_config(contents));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       device_settings_load(test_path, &config, error, sizeof(error)));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, demo_fs_remove_file_utf8(test_path));
    TEST_ASSERT_EQ_STR("QSYJC-C-01", config.model);
    TEST_ASSERT_EQ_STR("SN001", device_info_serial_number(&config));
    TEST_ASSERT_EQ_STR("1.2.3", device_info_software_version(&config));
    TEST_ASSERT_EQ_INT(25, config.sample_interval_ms);
    TEST_ASSERT_EQ_INT(250, config.publish_interval_ms);
    TEST_ASSERT_EQ_STR("custom-data", config.storage_root);
    TEST_ASSERT_EQ_INT(42, config.storage_min_free_bytes);
    TEST_ASSERT_EQ_STR("example.invalid", config.mqtt_broker);
    TEST_ASSERT_EQ_STR("user", config.mqtt_username);
    TEST_ASSERT_EQ_STR("", config.mqtt_password);
    TEST_ASSERT_EQ_INT(1, config.mqtt_qos);
    TEST_ASSERT_EQ_INT(500000, config.can_bitrate);
    TEST_ASSERT_EQ_STR("can1", config.can_interface);
    TEST_ASSERT_EQ_INT(9, config.mock_seed);
    return 0;
}

static int assert_rejected(const char *contents, const char *expected_error) {
    app_config_t config;
    char error[128] = {0};

    TEST_ASSERT_EQ_INT(0, write_config(contents));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_CONFIG_ERROR,
                       app_config_load(test_path, &config, error, sizeof(error)));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, demo_fs_remove_file_utf8(test_path));
    TEST_ASSERT_TRUE(strstr(error, expected_error) != NULL);
    return 0;
}

static int test_rejects_invalid_values_and_format(void) {
    char overlong_model[64];
    char overlong_ini[96];

    memset(overlong_model, 'a', sizeof(overlong_model) - 1U);
    overlong_model[sizeof(overlong_model) - 1U] = '\0';
    (void)snprintf(overlong_ini, sizeof(overlong_ini), "model=%s\n", overlong_model);

    TEST_ASSERT_EQ_INT(0, assert_rejected("sample_interval_ms=0\n", "sample_interval_ms"));
    TEST_ASSERT_EQ_INT(0, assert_rejected("mqtt_qos=2\n", "mqtt_qos"));
    TEST_ASSERT_EQ_INT(0, assert_rejected("unknown=value\n", "line 1: unknown key 'unknown'"));
    TEST_ASSERT_EQ_INT(0, assert_rejected("mock_seed=12oops\n", "mock_seed"));
    TEST_ASSERT_EQ_INT(0, assert_rejected(overlong_ini, "model"));
    TEST_ASSERT_EQ_INT(0, assert_rejected("model QSYJC-B-06\n", "line 1"));
    return 0;
}

static int test_validate_rejects_every_unterminated_fixed_string(void) {
    app_config_t config;
    char error[128];

#define ASSERT_UNTERMINATED_REJECTED(field)                                      \
    do {                                                                         \
        app_config_defaults(&config);                                             \
        memset(config.field, 'x', sizeof(config.field));                          \
        memset(error, 0, sizeof(error));                                          \
        TEST_ASSERT_EQ_INT(DEMO_STATUS_CONFIG_ERROR,                              \
                           app_config_validate(&config, error, sizeof(error)));    \
        TEST_ASSERT_TRUE(strstr(error, #field) != NULL);                           \
    } while (0)

    ASSERT_UNTERMINATED_REJECTED(model);
    ASSERT_UNTERMINATED_REJECTED(serial_number);
    ASSERT_UNTERMINATED_REJECTED(software_version);
    ASSERT_UNTERMINATED_REJECTED(storage_root);
    ASSERT_UNTERMINATED_REJECTED(mqtt_broker);
    ASSERT_UNTERMINATED_REJECTED(mqtt_username);
    ASSERT_UNTERMINATED_REJECTED(mqtt_password);
    ASSERT_UNTERMINATED_REJECTED(can_interface);
#undef ASSERT_UNTERMINATED_REJECTED
    return 0;
}

static int test_loads_utf8_config_filename(void) {
    static const char path[] = "test-output/配置-回归.ini";
    app_config_t config;
    char error[128] = {0};
    FILE *file;

    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       demo_fs_create_directories("test-output"));
    file = demo_fs_fopen_utf8(path, "wb");
    TEST_ASSERT_TRUE(file != NULL);
    TEST_ASSERT_TRUE(fputs("serial_number=UTF8-SN\n", file) != EOF);
    TEST_ASSERT_EQ_INT(0, fflush(file));
    TEST_ASSERT_EQ_INT(0, fclose(file));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_config_load(path, &config, error, sizeof(error)));
    TEST_ASSERT_EQ_STR("UTF8-SN", config.serial_number);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, demo_fs_remove_file_utf8(path));
    return 0;
}

static int test_reserved_publish_interval_is_not_a_sampling_constraint(void) {
    app_config_t config;
    char error[128] = {0};

    app_config_defaults(&config);
    config.sample_interval_ms = 50U;
    config.publish_interval_ms = 1U;
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       app_config_validate(&config, error, sizeof(error)));
    return 0;
}

int main(void) {
    TEST_RUN(test_defaults_and_facades);
    TEST_RUN(test_loads_overrides_and_accepted_ini_syntax);
    TEST_RUN(test_rejects_invalid_values_and_format);
    TEST_RUN(test_validate_rejects_every_unterminated_fixed_string);
    TEST_RUN(test_loads_utf8_config_filename);
    TEST_RUN(test_reserved_publish_interval_is_not_a_sampling_constraint);
    return 0;
}
