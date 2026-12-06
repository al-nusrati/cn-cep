#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "storage/manifest.hpp"
using namespace std;

// One shared file, as every peer knows it.
struct FileInfo {
    Manifest m;                        // name, size, file hash (= file id), chunk hashes
    uint32_t owner = 0;                // the peer that shared it; it keeps every chunk
    vector<vector<uint32_t>> holders;  // for each chunk: the peers that keep a copy
};

// FileInfo <-> bytes, for the KIND_FILE blob
// manifest_len(4) manifest  owner(4)  then per chunk: count(1) ids(4 each)
vector<uint8_t> file_info_to_bytes(const FileInfo& f);
FileInfo file_info_from_bytes(const vector<uint8_t>& data);   // throws if broken