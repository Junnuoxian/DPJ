#include "module_registry.h"

#include "daemon.h"
#include "device_register.h"
#include "heart_beat.h"
#include "led.h"
#include "lte.h"
#include "modbus.h"
#include "ota.h"
#include "rtc.h"
#include "uart.h"

const demo_module_t *const *module_registry_all(size_t *count) {
    static const demo_module_t *const modules[] = {
        &daemon_module,
        &device_register_module,
        &heart_beat_module,
        &led_module,
        &lte_module,
        &ota_module,
        &rtc_module,
        &uart_module,
        &modbus_module
    };

    if (count != NULL) {
        *count = sizeof(modules) / sizeof(modules[0]);
    }

    return modules;
}
