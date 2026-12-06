#include <cassert>
#include <iostream>
#include "storage/placement.hpp"
using namespace std;

int main() {
    assert(fnv1a("") == 0xcbf29ce484222325ULL);
    assert(fnv1a("a") == 0xaf63dc4c8601ec8cULL);

    string chunk = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
    vector<uint32_t> peers = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};

    // 2 different peers
    vector<uint32_t> h = pick_holders(chunk, peers);
    assert(h.size() == 2);
    assert(h[0] != h[1]);

    // same answer every time
    assert(pick_holders(chunk, peers) == h);

    // order of the list does not matter
    vector<uint32_t> reversed(peers.rbegin(), peers.rend());
    assert(pick_holders(chunk, reversed) == h);

    // removing a peer that was not chosen changes nothing
    vector<uint32_t> fewer;
    bool removed = false;
    for (uint32_t p : peers) {
        if (!removed && p != h[0] && p != h[1]) {
            removed = true;
            continue;
        }
        fewer.push_back(p);
    }
    assert(fewer.size() == 9);
    assert(pick_holders(chunk, fewer) == h);

    // small lists
    assert(pick_holders(chunk, {7}) == vector<uint32_t>{7});
    assert(pick_holders(chunk, {}).empty());

    cout << "all placement tests passed" << endl;
    return 0;
}