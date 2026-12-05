#include "common/crc32.hpp"

uint32_t crc32(const vector<uint8_t>& data) {
    uint32_t crc = 0xFFFFFFFF;

    for (uint8_t b : data) {
        crc ^= b;
        for (int i = 0; i < 8; i++) {
            if (crc & 1)
                crc = (crc >> 1) ^ 0xEDB88320;
            else
                crc >>= 1;
        }
    }

    return ~crc;
}