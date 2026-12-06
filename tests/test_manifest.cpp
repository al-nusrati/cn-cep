#include <cassert>
#include <fstream>
#include <iostream>
#include "storage/hash.hpp"
#include "storage/manifest.hpp"
using namespace std;

int main() {
    // a 150,000-byte test file
    vector<uint8_t> data(150000);
    for (size_t i = 0; i < data.size(); i++)
        data[i] = i % 251;
    ofstream out("manifest_test.bin", ios::binary);
    out.write((const char*)data.data(), data.size());
    out.close();

    Manifest m = make_manifest("manifest_test.bin");
    assert(m.name == "manifest_test.bin");
    assert(m.size == 150000);
    assert(m.file_hash == sha256_hex(data));
    assert(m.chunk_hashes.size() == 3);

    vector<uint8_t> first(data.begin(), data.begin() + 65536);
    assert(m.chunk_hashes[0] == sha256_hex(first));

    // to bytes and back
    vector<uint8_t> bytes = manifest_to_bytes(m);
    Manifest back = manifest_from_bytes(bytes);
    assert(back.name == m.name);
    assert(back.size == m.size);
    assert(back.file_hash == m.file_hash);
    assert(back.chunk_hashes == m.chunk_hashes);

    // cut short -> throws
    bytes.pop_back();
    bool threw = false;
    try {
        manifest_from_bytes(bytes);
    } catch (const exception&) {
        threw = true;
    }
    assert(threw);

    cout << "all manifest tests passed" << endl;
    return 0;
}