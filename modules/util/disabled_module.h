#ifndef DISABLED_MODULE_H
#define DISABLED_MODULE_H

#include "demo_module.h"

#define DEMO_DEFINE_DISABLED_MODULE(symbol_name, display_name)              \
    static demo_status_t symbol_name##_disabled(void) {                     \
        return DEMO_STATUS_DISABLED;                                        \
    }                                                                       \
    const demo_module_t symbol_name = {                                     \
        display_name, symbol_name##_disabled, symbol_name##_disabled,       \
        symbol_name##_disabled, symbol_name##_disabled                      \
    }

#endif
