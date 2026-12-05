#include "protocol/packet.hpp"
#include <cassert>
#include <iostream>
#include <stdexcept>

int main() {
    Header h;
    h.type = 0x10;
    h.flags = 1;
    h.channel = 1;
    h.sender = 0xDEADBEEF;
    h.seq = 7;
    h.ack = 3;
    h.sack = 0x5;
    vector<uint8_t> payload = {'h', 'i'};

    // pack then unpack gives back the same header and payload
    vector<uint8_t> p = pack(h, payload);
    assert(p.size() == 28 + 2);
    assert(p[0] == 0x50 && p[1] == 0x32);

    Header h2;
    vector<uint8_t> payload2;
    assert(unpack(p, h2, payload2));
    assert(h2.type == 0x10 && h2.flags == 1 && h2.channel == 1);
    assert(h2.sender == 0xDEADBEEF && h2.seq == 7 && h2.ack == 3 && h2.sack == 0x5);
    assert(payload2 == payload);

    // empty payload is exactly the header
    assert(pack(h, {}).size() == 28);

    // flipping one bit anywhere must be caught
    for (size_t i = 0; i < p.size(); i++) {
        vector<uint8_t> bad = p;
        bad[i] ^= 0x01;
        assert(!unpack(bad, h2, payload2));
    }

    // a packet cut short is refused
    vector<uint8_t> cut(p.begin(), p.end() - 1);
    assert(!unpack(cut, h2, payload2));

    // biggest allowed payload works, one more byte is refused
    vector<uint8_t> big(MAX_PACKET - HEADER_SIZE, 'x');
    assert(unpack(pack(h, big), h2, payload2));
    big.push_back('x');
    bool threw = false;
    try { pack(h, big); } catch (runtime_error&) { threw = true; }
    assert(threw);

    cout << "all packet tests passed" << endl;
}