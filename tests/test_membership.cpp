#include <cassert>
#include <iostream>
#include "core/membership.hpp"
using namespace std;

// One test peer: socket + reliable layer + membership, plus a log of events.
struct TestPeer {
    UdpSocket sock;
    Reliable rel;
    Membership mem;
    vector<string> events;

    TestPeer(uint32_t id, const string& name) : sock(0), rel(sock, id), mem(rel, id, name) {
        mem.on_join = [this](const Member& m) { events.push_back("joined " + m.name); };
        mem.on_left = [this](const Member& m, const string& why) { events.push_back("left " + m.name + " " + why); };
    }
    Address addr() { return make_address("127.0.0.1", sock.port()); }
};

vector<uint8_t> buf;   // one buffer for every receive

// run the given peers for some real time, like their main loops would
void run(vector<TestPeer*> peers, int ms) {
    uint64_t end = now_ms() + ms;
    Address from;
    Header h;
    vector<uint8_t> payload;
    while (now_ms() < end) {
        for (TestPeer* p : peers) {
            while (p->sock.receive(buf, from, 0)) {
                if (unpack(buf, h, payload) && p->rel.on_packet(h, from) && h.channel == CH_CONTROL)
                    p->mem.on_control(h, payload, from, now_ms());
            }
            for (const Pending& gone : p->rel.tick(now_ms()))
                p->mem.on_gave_up(gone, now_ms());
            p->mem.tick(now_ms());
        }
    }
}

int main() {
    // member list split into packets: 1000 members must fit and come back whole
    vector<Member> big;
    for (uint32_t i = 1; i <= 1000; i++) {
        Member m;
        m.id = i;
        m.addr = make_address("10.0.0.1", 5000 + i);
        m.name = "peer" + to_string(i);
        big.push_back(m);
    }
    auto parts = members_to_payloads(big);
    size_t total = 0;
    for (auto& part : parts) {
        assert(part.size() <= MAX_PACKET - HEADER_SIZE);
        total += members_from_payload(part).size();
    }
    assert(total == 1000);
    cout << "1000 members fit in " << parts.size() << " packets" << endl;

    TestPeer a(0xA, "a"), b(0xB, "b"), c(0xC, "c");

    // b and c join through a
    b.mem.join(a.addr(), now_ms());
    run({&a, &b, &c}, 300);
    c.mem.join(a.addr(), now_ms());
    run({&a, &b, &c}, 300);
    assert(a.mem.members().size() == 2);
    assert(b.mem.members().size() == 2);
    assert(c.mem.members().size() == 2);
    assert(b.mem.members().at(0xC).name == "c");    // b learned about c through c's HELLO

    // c crashes: it stops answering. a and b notice within a few seconds.
    run({&a, &b}, 6000);
    assert(a.mem.members().size() == 1 && b.mem.members().size() == 1);
    assert(a.mem.members().count(0xB) && b.mem.members().count(0xA));

    // b leaves properly
    b.mem.leave(now_ms());
    run({&a, &b}, 300);
    assert(a.mem.members().empty());
    assert(a.events.back() == "left b quit");

    cout << "events at a:";
    for (auto& e : a.events)
        cout << " [" << e << "]";
    cout << endl;
    cout << "all membership tests passed" << endl;
    return 0;
}