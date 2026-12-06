#include <cassert>
#include <iostream>
#include "net/reliable.hpp"
using namespace std;

// We pass our own "now" times to tick(), so no test has to sleep.
// "Losing" a packet = reading it from the socket and throwing it away.

UdpSocket sa(0), sb(0);
Reliable a(sa, 0xA);
Reliable b(sb, 0xB);
Address to_b, to_a;
vector<uint8_t> buf;   // one buffer for every receive
Address from;
Header h;
vector<uint8_t> payload;

// read one packet from a socket and unpack it
bool next(UdpSocket& s) {
    return s.receive(buf, from, 500) && unpack(buf, h, payload);
}

int acked = 0, lost = 0;

int main() {
    a.on_acked = [](const Pending&) { acked++; };
    a.on_lost = [](const Pending&) { lost++; };
    to_b = make_address("127.0.0.1", sb.port());
    to_a = make_address("127.0.0.1", sa.port());
    uint64_t t = 1000;

    // 1. normal: data arrives, ACK arrives, nothing left waiting
    uint32_t s1 = a.send(to_b, CH_CHAT, 0x02, {'h', 'i'}, t);
    assert(s1 == 1);
    assert(next(sb) && b.on_packet(h, from));          // new data
    assert(payload == vector<uint8_t>({'h', 'i'}));
    assert(next(sa) && h.type == T_ACK && h.ack == 1);
    assert(!a.on_packet(h, from));                     // ACKs are not data
    assert(a.waiting() == 0);

    // 2. data lost: timeout, same seq is sent again
    uint32_t s2 = a.send(to_b, CH_CHAT, 0x02, {'x'}, t);
    assert(next(sb));                                  // lost on the way
    assert(a.tick(t + 100).empty());                   // too early to resend
    assert(a.tick(t + 250).empty());                   // resent now
    assert(next(sb) && h.seq == s2 && b.on_packet(h, from));
    assert(next(sa) && !a.on_packet(h, from));
    assert(a.waiting() == 0);

    // 3. ACK lost: the resend is a duplicate, dropped but ACKed again
    uint32_t s3 = a.send(to_b, CH_CHAT, 0x02, {'y'}, t);
    assert(next(sb) && b.on_packet(h, from));          // b got it
    assert(next(sa));                                  // but the ACK is lost
    a.tick(t + 250);                                   // a resends
    assert(next(sb) && h.seq == s3 && !b.on_packet(h, from));   // duplicate
    assert(next(sa) && h.ack == s3 && !a.on_packet(h, from));   // second ACK works
    assert(a.waiting() == 0);

    // 4. channels count separately
    assert(a.send(to_b, CH_FILE, 0x02, {}, t) == 1);
    assert(next(sb) && b.on_packet(h, from) && h.channel == CH_FILE);
    assert(next(sa) && !a.on_packet(h, from));

    // 5. nobody answers: give up after MAX_TRIES sends
    UdpSocket gone(0);
    Address to_gone = make_address("127.0.0.1", gone.port());
    a.send(to_gone, CH_CHAT, 0x02, {'?'}, t);
    vector<Pending> failed;
    for (int i = 1; i <= MAX_TRIES; i++)
        failed = a.tick(t + i * 250);
    assert(failed.size() == 1 && failed[0].to.port == gone.port());
    assert(a.waiting() == 0);

    // 6. forget(): drops what is waiting for one address
    a.send(to_gone, CH_CHAT, 0x02, {'1'}, t);
    a.send(to_gone, CH_CHAT, 0x02, {'2'}, t);
    a.send(to_b, CH_CHAT, 0x02, {'3'}, t);
    a.forget(to_gone);
    assert(a.waiting() == 1);
    assert(next(sb) && b.on_packet(h, from));
    assert(next(sa) && !a.on_packet(h, from));
    assert(a.waiting() == 0);

    // the callbacks saw it all: 5 ACKed (tests 1-4 and 6), 3 lost (test 5 and the 2 forgotten)
    assert(acked == 5 && lost == 3);

    cout << "all reliable tests passed" << endl;
    return 0;
}