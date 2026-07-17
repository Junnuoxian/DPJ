#ifndef DEMO_MODULE_H
#define DEMO_MODULE_H

#include "demo_status.h"

typedef struct demo_module {
    const char *name;
    demo_status_t (*initialize)(void);
    demo_status_t (*start)(void);
    demo_status_t (*stop)(void);
    demo_status_t (*status)(void);
} demo_module_t;

#endif
