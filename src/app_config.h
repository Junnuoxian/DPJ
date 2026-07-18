#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include <stddef.h>
#include <stdint.h>

#include "demo_status.h"

#define DEMO_PATH_MAX 260U

typedef struct app_config {
    char model[32];
    char serial_number[32];
    char software_version[16];
    uint32_t sample_interval_ms;
    /* Reserved for a future broker-drain worker; not used for sampling. */
    uint32_t publish_interval_ms;
    char storage_root[DEMO_PATH_MAX];
    uint64_t storage_min_free_bytes;
    char mqtt_broker[128];
    char mqtt_username[64];
    char mqtt_password[64];
    uint8_t mqtt_qos;
    uint32_t can_bitrate;
    char can_interface[16];
    uint32_t mock_seed;
} app_config_t;

void app_config_defaults(app_config_t *config);
demo_status_t app_config_load(const char *path, app_config_t *config,
                              char *error, size_t error_capacity);
demo_status_t app_config_validate(const app_config_t *config,
                                  char *error, size_t error_capacity);

#endif
