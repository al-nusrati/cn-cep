#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include "storage/chunker.hpp"
using namespace std;

vector<uint8_t> make_bytes(size_t n) {
    vector<uint8_t> v(n);
    for (size_t i = 0; i < n; i++)
        v[i] = i % 251;
    return v;
}

void write_file(const string& path, const vector<uint8_t>& data) {
    ofstream out(path, ios::binary);
    out.write((const char*)data.data(), data.size());
}

vector<uint8_t> read_file(const string& path) {
    ifstream in(path, ios::binary);
    return vector<uint8_t>(istreambuf_iterator<char>(in), istreambuf_iterator<char>());
}

void check(size_t size, vector<size_t> expected) {
    write_file("chunk_in.bin", make_bytes(size));

    auto chunks = split_file("chunk_in.bin");
    assert(chunks.size() == expected.size());
    for (size_t i = 0; i < chunks.size(); i++)
        assert(chunks[i].size() == expected[i]);

    join_chunks(chunks, "chunk_out.bin");
    assert(read_file("chunk_out.bin") == read_file("chunk_in.bin"));
}

int main() {
    check(0, {});
    check(100, {100});
    check(131072, {65536, 65536});
    check(150000, {65536, 65536, 18928});

    bool threw = false;
    try {
        split_file("no_such_file.bin");
    } catch (const exception&) {
        threw = true;
    }
    assert(threw);

    cout << "all chunker tests passed" << endl;
    return 0;
}