#ifndef PACKET_H
#define PACKET_H

#include <stdint.h>
#include <stddef.h>

#define MAX_PAYLOAD_SIZE       64

// Packet framing state machine states
enum ModemRxState {
    STATE_IDLE_CARRIER = 0,
    STATE_PREAMBLE_SYNC,
    STATE_READ_LENGTH,
    STATE_READ_PAYLOAD,
    STATE_READ_CRC,
    STATE_VERIFY_END
};

// Modem framing structure
struct ModemPacket {
    uint8_t length;
    uint8_t payload[MAX_PAYLOAD_SIZE];
    uint8_t crc8;
    bool    valid;
};

// Conversion helper: 3 trits to 4-bit nibble (base-3)
static inline uint8_t trits_to_nibble(uint8_t t2, uint8_t t1, uint8_t t0) {
    return (t2 * 9) + (t1 * 3) + t0;
}

// Conversion helper: 4-bit nibble to 3 trits (base-3)
static inline void nibble_to_trits(uint8_t nibble, uint8_t trits[3]) {
    trits[2] = (nibble / 9) % 3;
    trits[1] = (nibble / 3) % 3;
    trits[0] = nibble % 3;
}

#endif // PACKET_H
