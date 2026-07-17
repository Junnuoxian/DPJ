#ifndef DEMO_CRC16_H
#define DEMO_CRC16_H

#include <stddef.h>
#include <stdint.h>

uint16_t demo_crc16_modbus(const uint8_t *data, size_t length);

#endif
