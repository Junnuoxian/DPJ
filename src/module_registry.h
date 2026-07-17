#ifndef MODULE_REGISTRY_H
#define MODULE_REGISTRY_H

#include "demo_module.h"

#include <stddef.h>

const demo_module_t *const *module_registry_all(size_t *count);

#endif
