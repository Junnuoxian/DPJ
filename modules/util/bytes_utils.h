#ifndef DEMO_BYTES_UTILS_H
#define DEMO_BYTES_UTILS_H

#include <stdint.h>

void demo_write_i16_be(uint8_t output[2], int16_t value);
int16_t demo_read_i16_be(const uint8_t input[2]);

#endif
