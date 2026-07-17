#ifndef DEVICE_INFO_H
#define DEVICE_INFO_H

#include "app_config.h"

const char *device_info_model(const app_config_t *config);
const char *device_info_serial_number(const app_config_t *config);
const char *device_info_software_version(const app_config_t *config);

#endif
