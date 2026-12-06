#include "storage/chunker.hpp"
#include <fstream>
#include <stdexcept>

vector<vector<uint8_t>> split_file(const string& path) {
    ifstream in(path, ios::binary);
    if (!in)
        throw runtime_error("cannot open " + path);

    vector<vector<uint8_t>> chunks;
    while (true) {
        vector<uint8_t> chunk(CHUNK_SIZE);
        in.read((char*)chunk.data(), CHUNK_SIZE);

        size_t got = in.gcount();
        if (got == 0)
            break;

        chunk.resize(got);
        chunks.push_back(chunk);
    }
    return chunks;
}

void join_chunks(const vector<vector<uint8_t>>& chunks, const string& path) {
    ofstream out(path, ios::binary);
    if (!out)
        throw runtime_error("cannot create " + path);

    for (const auto& chunk : chunks)
        out.write((const char*)chunk.data(), chunk.size());
}