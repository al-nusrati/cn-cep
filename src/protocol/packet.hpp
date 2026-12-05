#pragma once
#include <cstdint>
#include <vector>
using namespace std;

const uint16_t MAGIC = 0x5032;     // "P2"
const uint8_t VERSION = 1;
const size_t HEADER_SIZE = 28;
const size_t MAX_PACKET = 1400;    // below 1472, so IP never splits our packets

// Every packet starts with this 28-byte header (big-endian):
//  0 magic(2)  2 version(1)  3 type(1)  4 flags(1)  5 channel(1)
//  6 sender(4) 10 seq(4)    14 ack(4)  18 sack(4)  22 payload_len(2)  24 checksum(4)
// magic, version, payload_len and checksum are filled in by pack().
struct Header {
    uint8_t type = 0;
    uint8_t flags = 0;
    uint8_t channel = 0;
    uint32_t sender = 0;
    uint32_t seq = 0;
    uint32_t ack = 0;
    uint32_t sack = 0;
};

vector<uint8_t> pack(const Header& h, const vector<uint8_t>& payload);
bool unpack(const vector<uint8_t>& packet, Header& h, vector<uint8_t>& payload);