#include "storage/placement.hpp"
#include <algorithm>

uint64_t fnv1a(const string& s) {
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    return h;
}

vector<uint32_t> pick_holders(const string& chunk_hash, const vector<uint32_t>& peers, int r) {
    // Peer id goes first: FNV-1a mixes the last characters weakly,
    // so the long chunk hash must come last for an even spread.
    vector<pair<uint64_t, uint32_t>> scored;
    for (uint32_t p : peers)
        scored.push_back({fnv1a(to_string(p) + ":" + chunk_hash), p});

    // highest score first
    sort(scored.rbegin(), scored.rend());

    vector<uint32_t> holders;
    for (int i = 0; i < r && i < (int)scored.size(); i++)
        holders.push_back(scored[i].second);
    return holders;
}