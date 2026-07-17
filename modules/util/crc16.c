#include "crc16.h"

uint16_t demo_crc16_modbus(const uint8_t *data, size_t length) {
    uint16_t crc = 0xFFFFU;

    if (data == NULL && length != 0U) return 0U;
    for (size_t index = 0U; index < length; ++index) {
        crc ^= data[index];
        for (unsigned int bit = 0U; bit < 8U; ++bit) {
            crc = (crc & 1U) != 0U ? (uint16_t)((crc >> 1) ^ 0xA001U) : (uint16_t)(crc >> 1);
        }
    }
    return crc;
}
