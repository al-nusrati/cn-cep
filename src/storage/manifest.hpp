#pragma once
#include <cstdint>
#include <string>
#include <vector>
using namespace std;

// Everything another peer needs to know to download a file.
struct Manifest {
    string name;
    uint64_t size = 0;
    string file_hash;              // also the file id
    vector<string> chunk_hashes;   // in order
};

Manifest make_manifest(const string& path);
vector<uint8_t> manifest_to_bytes(const Manifest& m);
Manifest manifest_from_bytes(const vector<uint8_t>& data);