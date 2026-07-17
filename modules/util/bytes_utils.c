#include "bytes_utils.h"

#include <limits.h>

void demo_write_i16_be(uint8_t output[2], int16_t value) {
    uint16_t bits = (uint16_t)value;

    output[0] = (uint8_t)(bits >> 8);
    output[1] = (uint8_t)bits;
}

int16_t demo_read_i16_be(const uint8_t input[2]) {
    uint16_t bits = ((uint16_t)input[0] << 8) | input[1];

    if (bits <= INT16_MAX) return (int16_t)bits;
    return (int16_t)(-1 - (int16_t)(UINT16_MAX - bits));
}
