#ifndef DEVICE_SETTINGS_H
#define DEVICE_SETTINGS_H

#include <stddef.h>

#include "app_config.h"

demo_status_t device_settings_load(const char *path, app_config_t *config,
                                   char *error, size_t error_capacity);

#endif
