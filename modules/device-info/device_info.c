#include "device_info.h"

const char *device_info_model(const app_config_t *config) {
    return config == NULL ? NULL : config->model;
}

const char *device_info_serial_number(const app_config_t *config) {
    return config == NULL ? NULL : config->serial_number;
}

const char *device_info_software_version(const app_config_t *config) {
    return config == NULL ? NULL : config->software_version;
}
