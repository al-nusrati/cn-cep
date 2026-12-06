#pragma once
#include <cstdint>
#include <string>
#include <vector>
using namespace std;

const size_t CHUNK_SIZE = 64 * 1024;

// Cut a file into 64 KiB pieces. The last piece is whatever is left.
vector<vector<uint8_t>> split_file(const string& path);

// Write the pieces back, in order, into one file.
void join_chunks(const vector<vector<uint8_t>>& chunks, const string& path);