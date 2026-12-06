#pragma once
#include <cstdint>
#include <string>
#include <vector>
using namespace std;

// 64-bit FNV-1a hash of a string.
uint64_t fnv1a(const string& s);

// Choose the r peers that keep this chunk (rendezvous hashing).
// Every peer runs this on the same list and gets the same answer.
vector<uint32_t> pick_holders(const string& chunk_hash, const vector<uint32_t>& peers, int r = 2);