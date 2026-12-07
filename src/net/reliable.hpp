#pragma once
#include <cstdint>
#include <functional>
#include <set>
#include <tuple>
#include <vector>
#include "net/udp.hpp"
#include "protocol/packet.hpp"
using namespace std;

const uint8_t T_ACK = 0x01;     // packet type: "I got your seq"
const int RTO_MS = 200;         // resend if no ACK within this time
const int MAX_TRIES = 10;       // after this many sends (about 2 s), give up

uint64_t now_ms();

// One packet we sent and are still waiting to hear an ACK for.
struct Pending {
    Address to;
    uint8_t channel = 0;
    uint32_t seq = 0;
    vector<uint8_t> packet;     // packed bytes, ready to send again
    uint64_t sent_at = 0;
    int tries = 0;
};

// Reliable delivery over UDP, using only ACKs and timeouts:
//  - every data packet gets a seq number (one counter per channel)
//  - the receiver answers every data packet with an ACK
//  - no ACK within RTO_MS -> send the same packet again
//  - the receiver drops duplicates, but still ACKs them (the ACK may have been lost)
class Reliable {
public:
    Reliable(UdpSocket& sock, uint32_t my_id);

    // send a payload that must arrive; returns its seq
    uint32_t send(const Address& to, uint8_t channel, uint8_t type,
                  const vector<uint8_t>& payload, uint64_t now);

    // give every arriving packet to this. Returns true only for NEW data
    // that the caller should handle; ACKs and duplicates return false.
    bool on_packet(const Header& h, const Address& from);

    // call often: resends what timed out, returns the packets we gave up on
    vector<Pending> tick(uint64_t now);

    // drop everything still waiting for this address (the peer is gone)
    void forget(const Address& to);

    size_t waiting() const { return pending.size(); }

    // how many packets of one channel still wait for an ACK
    size_t waiting_on(uint8_t channel) const;

    // optional: told when one of our packets is ACKed, or lost for good
    // (gave up after MAX_TRIES, or dropped by forget())
    function<void(const Pending&)> on_acked = [](const Pending&) {};
    function<void(const Pending&)> on_lost = [](const Pending&) {};

private:
    UdpSocket& sock;
    uint32_t my_id;
    uint32_t next_seq[3] = {1, 1, 1};   // one counter per channel
    vector<Pending> pending;
    set<tuple<uint32_t, uint8_t, uint32_t>> seen;   // (sender, channel, seq) we already got
};