#include <cassert>
#include <iostream>
#include "storage/hash.hpp"
#include "storage/placement.hpp"
using namespace std;

const int PEERS = 1000;
const int CHUNKS = 10000;

int main() {
    vector<uint32_t> peers;
    for (uint32_t p = 1; p <= PEERS; p++)
        peers.push_back(p);

    // dummy chunk hashes
    vector<string> chunks;
    for (int i = 0; i < CHUNKS; i++) {
        string text = "chunk " + to_string(i);
        chunks.push_back(sha256_hex(vector<uint8_t>(text.begin(), text.end())));
    }

    // place every chunk and count copies per peer
    vector<vector<uint32_t>> before;
    vector<int> count(PEERS + 1, 0);
    for (const string& c : chunks) {
        vector<uint32_t> h = pick_holders(c, peers);
        before.push_back(h);
        for (uint32_t p : h)
            count[p]++;
    }

    int lowest = count[1], highest = count[1];
    for (int p = 1; p <= PEERS; p++) {
        lowest = min(lowest, count[p]);
        highest = max(highest, count[p]);
    }
    double average = 2.0 * CHUNKS / PEERS;

    cout << "peers: " << PEERS << ", chunks: " << CHUNKS << ", copies: " << 2 * CHUNKS << endl;
    cout << "copies per peer: lowest " << lowest << ", highest " << highest
         << ", average " << average << endl;
    assert(highest <= 2.5 * average);

    // peer 1 leaves: only its chunks get a new holder
    vector<uint32_t> left(peers.begin() + 1, peers.end());
    int moved = 0;
    for (int i = 0; i < CHUNKS; i++) {
        vector<uint32_t> after = pick_holders(chunks[i], left);
        bool had_peer_1 = (before[i][0] == 1 || before[i][1] == 1);
        if (had_peer_1)
            moved++;
        else
            assert(after == before[i]);
    }
    cout << "peer 1 left: " << moved << " chunks got a new holder, all others stayed" << endl;

    cout << "all 1000-peer tests passed" << endl;
    return 0;
}