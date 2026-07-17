#include "device_settings.h"

demo_status_t device_settings_load(const char *path, app_config_t *config,
                                   char *error, size_t error_capacity) {
    return app_config_load(path, config, error, error_capacity);
}
