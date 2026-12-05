#include "common/crc32.hpp"
#include <cassert>
#include <iostream>
#include <string>

vector<uint8_t> bytes(const string& s) {
    return vector<uint8_t>(s.begin(), s.end());
}

int main() {
    // known answers for standard CRC-32
    assert(crc32(bytes("")) == 0x00000000);
    assert(crc32(bytes("123456789")) == 0xCBF43926);
    assert(crc32(bytes("The quick brown fox jumps over the lazy dog")) == 0x414FA339);

    // flipping a single bit must change the checksum
    vector<uint8_t> packet = bytes("hello peer");
    uint32_t before = crc32(packet);
    packet[3] ^= 0x01;
    assert(crc32(packet) != before);

    cout << "all crc32 tests passed" << endl;
}