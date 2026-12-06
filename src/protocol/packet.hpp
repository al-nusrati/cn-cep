#pragma once
#include <cstdint>
#include <vector>
using namespace std;

const uint16_t MAGIC = 0x5032;     // "P2"
const uint8_t VERSION = 1;
const size_t HEADER_SIZE = 28;
const size_t MAX_PACKET = 1400;    // stays under the 1472-byte UDP payload limit

// channels: each one has its own seq numbers
const uint8_t CH_CONTROL = 0;      // join, heartbeat, leave
const uint8_t CH_CHAT = 1;         // group messages and DMs
const uint8_t CH_FILE = 2;         // manifests and chunks

//  0 magic(2)   2 version(1)   3 type(1)   4 flags(1)   5 channel(1)
//  6 sender(4) 10 seq(4)      14 ack(4)   18 sack(4)   22 payload_len(2)
// 24 checksum(4)               28 payload ...
struct Header {
    uint8_t type = 0;
    uint8_t flags = 0;
    uint8_t channel = 0;
    uint32_t sender = 0;
    uint32_t seq = 0;
    uint32_t ack = 0;
    uint32_t sack = 0;             // reserved, always 0 for now
};

// header + payload -> bytes ready for sendto(). Throws if too big.
vector<uint8_t> pack(const Header& h, const vector<uint8_t>& payload);

// bytes from recvfrom() -> header + payload. False if the packet is bad.
bool unpack(const vector<uint8_t>& packet, Header& h, vector<uint8_t>& payload);