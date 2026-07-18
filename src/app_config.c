#include "app_config.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fs_io.h"

#define APP_CONFIG_LINE_MAX 512U

static void set_error(char *error, size_t error_capacity, const char *format, ...) {
    va_list arguments;

    if (error == NULL || error_capacity == 0U) {
        return;
    }
    va_start(arguments, format);
    (void)vsnprintf(error, error_capacity, format, arguments);
    va_end(arguments);
}

static char *trim_ascii(char *text) {
    char *end;

    while (*text == ' ' || *text == '\t' || *text == '\r' || *text == '\n' ||
           *text == '\f' || *text == '\v') {
        ++text;
    }
    end = text + strlen(text);
    while (end > text && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' ||
                          end[-1] == '\n' || end[-1] == '\f' || end[-1] == '\v')) {
        --end;
    }
    *end = '\0';
    return text;
}

static demo_status_t copy_string(char *destination, size_t capacity, const char *value,
                                 const char *key, unsigned long line_number,
                                 char *error, size_t error_capacity) {
    size_t length = strlen(value);

    if (length >= capacity) {
        set_error(error, error_capacity, "line %lu: value too long for %s", line_number, key);
        return DEMO_STATUS_CONFIG_ERROR;
    }
    memcpy(destination, value, length + 1U);
    return DEMO_STATUS_OK;
}

static demo_status_t parse_u32(const char *value, uint32_t *output, const char *key,
                               unsigned long line_number, char *error,
                               size_t error_capacity) {
    char *end;
    unsigned long parsed;

    if (*value == '-' || *value == '\0') {
        set_error(error, error_capacity, "line %lu: invalid %s", line_number, key);
        return DEMO_STATUS_CONFIG_ERROR;
    }
    errno = 0;
    parsed = strtoul(value, &end, 10);
    if (errno == ERANGE || *end != '\0' || parsed > UINT32_MAX) {
        set_error(error, error_capacity, "line %lu: invalid %s", line_number, key);
        return DEMO_STATUS_CONFIG_ERROR;
    }
    *output = (uint32_t)parsed;
    return DEMO_STATUS_OK;
}

static demo_status_t parse_u64(const char *value, uint64_t *output, const char *key,
                               unsigned long line_number, char *error,
                               size_t error_capacity) {
    char *end;
    unsigned long long parsed;

    if (*value == '-' || *value == '\0') {
        set_error(error, error_capacity, "line %lu: invalid %s", line_number, key);
        return DEMO_STATUS_CONFIG_ERROR;
    }
    errno = 0;
    parsed = strtoull(value, &end, 10);
    if (errno == ERANGE || *end != '\0') {
        set_error(error, error_capacity, "line %lu: invalid %s", line_number, key);
        return DEMO_STATUS_CONFIG_ERROR;
    }
    *output = (uint64_t)parsed;
    return DEMO_STATUS_OK;
}

static demo_status_t parse_u8(const char *value, uint8_t *output, const char *key,
                              unsigned long line_number, char *error,
                              size_t error_capacity) {
    uint32_t parsed;
    demo_status_t status = parse_u32(value, &parsed, key, line_number, error, error_capacity);

    if (status != DEMO_STATUS_OK) {
        return status;
    }
    if (parsed > UINT8_MAX) {
        set_error(error, error_capacity, "line %lu: invalid %s", line_number, key);
        return DEMO_STATUS_CONFIG_ERROR;
    }
    *output = (uint8_t)parsed;
    return DEMO_STATUS_OK;
}

void app_config_defaults(app_config_t *config) {
    if (config == NULL) {
        return;
    }
    memset(config, 0, sizeof(*config));
    (void)snprintf(config->model, sizeof(config->model), "%s", "QSYJC-B-06");
    (void)snprintf(config->serial_number, sizeof(config->serial_number), "%s", "changeit");
    (void)snprintf(config->software_version, sizeof(config->software_version), "%s", "0.1.0");
    config->sample_interval_ms = 20U;
    config->publish_interval_ms = 10000U;
    (void)snprintf(config->storage_root, sizeof(config->storage_root), "%s", "runtime-data");
    config->storage_min_free_bytes = UINT64_C(8589934592);
    config->mqtt_qos = 1U;
    config->can_bitrate = 250000U;
    (void)snprintf(config->can_interface, sizeof(config->can_interface), "%s", "can0");
    config->mock_seed = 20260717U;
}

demo_status_t app_config_validate(const app_config_t *config,
                                  char *error, size_t error_capacity) {
    if (config == NULL) {
        set_error(error, error_capacity, "configuration is required");
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
#define REQUIRE_TERMINATED(field)                                                \
    do {                                                                         \
        if (memchr(config->field, '\0', sizeof(config->field)) == NULL) {         \
            set_error(error, error_capacity, #field " must be NUL-terminated"); \
            return DEMO_STATUS_CONFIG_ERROR;                                     \
        }                                                                        \
    } while (0)
    REQUIRE_TERMINATED(model);
    REQUIRE_TERMINATED(serial_number);
    REQUIRE_TERMINATED(software_version);
    REQUIRE_TERMINATED(storage_root);
    REQUIRE_TERMINATED(mqtt_broker);
    REQUIRE_TERMINATED(mqtt_username);
    REQUIRE_TERMINATED(mqtt_password);
    REQUIRE_TERMINATED(can_interface);
#undef REQUIRE_TERMINATED
    if (config->model[0] == '\0') {
        set_error(error, error_capacity, "model must not be empty");
    } else if (config->serial_number[0] == '\0') {
        set_error(error, error_capacity, "serial_number must not be empty");
    } else if (config->sample_interval_ms < 1U || config->sample_interval_ms > 60000U) {
        set_error(error, error_capacity, "sample_interval_ms must be 1..60000");
    } else if (config->publish_interval_ms < 1U ||
               config->publish_interval_ms > 3600000U) {
        set_error(error, error_capacity,
                  "reserved publish_interval_ms must be 1..3600000");
    } else if (config->storage_root[0] == '\0') {
        set_error(error, error_capacity, "storage_root must not be empty");
    } else if (config->mqtt_qos != 1U) {
        set_error(error, error_capacity, "mqtt_qos must be 1");
    } else if (config->can_bitrate != 250000U && config->can_bitrate != 500000U) {
        set_error(error, error_capacity, "can_bitrate must be 250000 or 500000");
    } else if (config->mock_seed == 0U) {
        set_error(error, error_capacity, "mock_seed must not be zero");
    } else {
        return DEMO_STATUS_OK;
    }
    return DEMO_STATUS_CONFIG_ERROR;
}

static demo_status_t apply_value(app_config_t *config, const char *key, const char *value,
                                 unsigned long line_number, char *error,
                                 size_t error_capacity) {
    if (strcmp(key, "model") == 0) {
        return copy_string(config->model, sizeof(config->model), value, key, line_number, error, error_capacity);
    }
    if (strcmp(key, "serial_number") == 0) {
        return copy_string(config->serial_number, sizeof(config->serial_number), value, key, line_number, error, error_capacity);
    }
    if (strcmp(key, "software_version") == 0) {
        return copy_string(config->software_version, sizeof(config->software_version), value, key, line_number, error, error_capacity);
    }
    if (strcmp(key, "sample_interval_ms") == 0) {
        return parse_u32(value, &config->sample_interval_ms, key, line_number, error, error_capacity);
    }
    if (strcmp(key, "publish_interval_ms") == 0) {
        return parse_u32(value, &config->publish_interval_ms, key, line_number, error, error_capacity);
    }
    if (strcmp(key, "storage_root") == 0) {
        return copy_string(config->storage_root, sizeof(config->storage_root), value, key, line_number, error, error_capacity);
    }
    if (strcmp(key, "storage_min_free_bytes") == 0) {
        return parse_u64(value, &config->storage_min_free_bytes, key, line_number, error, error_capacity);
    }
    if (strcmp(key, "mqtt_broker") == 0) {
        return copy_string(config->mqtt_broker, sizeof(config->mqtt_broker), value, key, line_number, error, error_capacity);
    }
    if (strcmp(key, "mqtt_username") == 0) {
        return copy_string(config->mqtt_username, sizeof(config->mqtt_username), value, key, line_number, error, error_capacity);
    }
    if (strcmp(key, "mqtt_password") == 0) {
        return copy_string(config->mqtt_password, sizeof(config->mqtt_password), value, key, line_number, error, error_capacity);
    }
    if (strcmp(key, "mqtt_qos") == 0) {
        return parse_u8(value, &config->mqtt_qos, key, line_number, error, error_capacity);
    }
    if (strcmp(key, "can_bitrate") == 0) {
        return parse_u32(value, &config->can_bitrate, key, line_number, error, error_capacity);
    }
    if (strcmp(key, "can_interface") == 0) {
        return copy_string(config->can_interface, sizeof(config->can_interface), value, key, line_number, error, error_capacity);
    }
    if (strcmp(key, "mock_seed") == 0) {
        return parse_u32(value, &config->mock_seed, key, line_number, error, error_capacity);
    }
    set_error(error, error_capacity, "line %lu: unknown key '%s'", line_number, key);
    return DEMO_STATUS_CONFIG_ERROR;
}

demo_status_t app_config_load(const char *path, app_config_t *config,
                              char *error, size_t error_capacity) {
    FILE *file;
    char line[APP_CONFIG_LINE_MAX];
    unsigned long line_number = 0U;
    demo_status_t status = DEMO_STATUS_OK;

    if (path == NULL || config == NULL) {
        set_error(error, error_capacity, "path and configuration are required");
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    file = demo_fs_fopen_utf8(path, "rb");
    if (file == NULL) {
        set_error(error, error_capacity, "unable to open configuration");
        return DEMO_STATUS_IO_ERROR;
    }
    app_config_defaults(config);
    while (fgets(line, sizeof(line), file) != NULL) {
        char *key;
        char *value;
        char *separator;

        ++line_number;
        if (strchr(line, '\n') == NULL && !feof(file)) {
            set_error(error, error_capacity, "line %lu: line is too long", line_number);
            status = DEMO_STATUS_CONFIG_ERROR;
            break;
        }
        key = trim_ascii(line);
        if (*key == '\0' || *key == '#' || *key == ';' ||
            (key[0] == '[' && key[strlen(key) - 1U] == ']')) {
            continue;
        }
        separator = strchr(key, '=');
        if (separator == NULL) {
            set_error(error, error_capacity, "line %lu: expected key=value", line_number);
            status = DEMO_STATUS_CONFIG_ERROR;
            break;
        }
        *separator = '\0';
        value = trim_ascii(separator + 1);
        key = trim_ascii(key);
        if (*key == '\0') {
            set_error(error, error_capacity, "line %lu: key is required", line_number);
            status = DEMO_STATUS_CONFIG_ERROR;
            break;
        }
        status = apply_value(config, key, value, line_number, error, error_capacity);
        if (status != DEMO_STATUS_OK) {
            break;
        }
    }
    if (status == DEMO_STATUS_OK && ferror(file) != 0) {
        set_error(error, error_capacity, "error reading configuration");
        status = DEMO_STATUS_IO_ERROR;
    }
    if (fclose(file) != 0 && status == DEMO_STATUS_OK) {
        set_error(error, error_capacity, "error closing configuration");
        status = DEMO_STATUS_IO_ERROR;
    }
    if (status != DEMO_STATUS_OK) {
        return status;
    }
    return app_config_validate(config, error, error_capacity);
}
