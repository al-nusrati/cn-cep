#include <cassert>
#include <chrono>
#include <iostream>
#include "net/udp.hpp"
#include "protocol/packet.hpp"
using namespace std;

int main() {
    // addresses
    Address a = make_address("127.0.0.1", 5001);
    assert(a.ip == 0x7F000001 && a.port == 5001);
    assert(addr_text(a) == "127.0.0.1:5001");
    bool threw = false;
    try {
        make_address("300.1.1.1", 1);
    } catch (const exception&) {
        threw = true;
    }
    assert(threw);

    // two sockets on free ports
    UdpSocket s1(0), s2(0);
    assert(s1.port() != 0 && s2.port() != 0);

    // send one packet from s1 to s2
    Header h;
    h.channel = CH_CHAT;
    h.sender = 0x1234;
    h.seq = 1;
    s1.send_to(pack(h, {'h', 'e', 'y'}), make_address("127.0.0.1", s2.port()));

    vector<uint8_t> buf;   // the one buffer, reused below
    Address from;
    assert(s2.receive(buf, from, 1000));
    assert(from.port == s1.port());

    Header got;
    vector<uint8_t> payload;
    assert(unpack(buf, got, payload));
    assert(got.seq == 1 && got.sender == 0x1234);
    assert(payload == vector<uint8_t>({'h', 'e', 'y'}));

    // a smaller packet into the same buffer: size must shrink to fit
    s1.send_to(pack(h, {}), make_address("127.0.0.1", s2.port()));
    assert(s2.receive(buf, from, 1000));
    assert(buf.size() == HEADER_SIZE);

    // nothing sent: receive gives up after about the timeout
    auto start = chrono::steady_clock::now();
    assert(!s2.receive(buf, from, 200));
    auto ms = chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now() - start).count();
    assert(ms >= 150);

    cout << "all udp tests passed" << endl;
    return 0;
}