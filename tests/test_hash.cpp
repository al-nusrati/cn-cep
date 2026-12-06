#include <cassert>
#include <iostream>
#include "storage/hash.hpp"
using namespace std;

vector<uint8_t> bytes_of(const string& s) {
    return vector<uint8_t>(s.begin(), s.end());
}

int main() {
    assert(sha256_hex({}) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    assert(sha256_hex(bytes_of("abc")) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");

    // one flipped bit gives a different hash
    vector<uint8_t> data = bytes_of("abc");
    data[1] ^= 0x01;
    assert(sha256_hex(data) != sha256_hex(bytes_of("abc")));

    // always 64 characters
    assert(sha256_hex(vector<uint8_t>(100000, 7)).size() == 64);

    cout << "all hash tests passed" << endl;
    return 0;
}