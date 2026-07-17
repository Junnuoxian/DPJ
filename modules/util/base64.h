#ifndef DEMO_BASE64_H
#define DEMO_BASE64_H

#include <stddef.h>
#include <stdint.h>

#include "demo_status.h"

demo_status_t demo_base64_encode(const uint8_t *input, size_t input_length,
                                 char *output, size_t output_capacity,
                                 size_t *written);
demo_status_t demo_base64_decode(const char *input, uint8_t *output,
                                 size_t output_capacity, size_t *written);

#endif
