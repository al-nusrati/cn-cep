#pragma once
#include <cstdint>
#include <vector>
using namespace std;

// Standard CRC-32 (same result as zlib / Python's zlib.crc32).
uint32_t crc32(const vector<uint8_t>& data);