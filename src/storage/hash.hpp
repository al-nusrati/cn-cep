#pragma once
#include <cstdint>
#include <string>
#include <vector>
using namespace std;

// SHA-256 of some bytes, as 64 hex characters.
string sha256_hex(const vector<uint8_t>& data);