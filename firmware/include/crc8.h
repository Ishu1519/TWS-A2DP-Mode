#ifndef CRC8_H
#define CRC8_H

#include <stdint.h>
#include <stddef.h>

/**
 * @brief Computes standard CRC-8 (Polynomial: 0x07, Initial: 0x00)
 * 
 * Used for framing integrity verification over the wireless audio modem link.
 */
static inline uint8_t crc8_update(uint8_t crc, uint8_t data) {
    crc ^= data;
    for (uint8_t i = 0; i < 8; i++) {
        if (crc & 0x80) {
            crc = (crc << 1) ^ 0x07;
        } else {
            crc <<= 1;
        }
    }
    return crc;
}

static inline uint8_t crc8_calculate(const uint8_t *data, size_t length) {
    uint8_t crc = 0x00;
    for (size_t i = 0; i < length; i++) {
        crc = crc8_update(crc, data[i]);
    }
    return crc;
}

#endif // CRC8_H
