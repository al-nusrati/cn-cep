#include "storage/hash.hpp"
#include "picosha2.h"

string sha256_hex(const vector<uint8_t>& data) {
    return picosha2::hash256_hex_string(data);
}