#include "net/reliable.hpp"
#include <chrono>
#include <iostream>

uint64_t now_ms() {
    using namespace chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

Reliable::Reliable(UdpSocket& sock, uint32_t my_id) : sock(sock), my_id(my_id) {}

uint32_t Reliable::send(const Address& to, uint8_t channel, uint8_t type,
                        const vector<uint8_t>& payload, uint64_t now) {
    if (channel > CH_FILE)
        throw runtime_error("unknown channel");

    Header h;
    h.type = type;
    h.channel = channel;
    h.sender = my_id;
    h.seq = next_seq[channel]++;

    Pending p;
    p.to = to;
    p.channel = channel;
    p.seq = h.seq;
    p.packet = pack(h, payload);
    p.sent_at = now;
    p.tries = 1;

    sock.send_to(p.packet, to);
    pending.push_back(p);
    return h.seq;
}

bool Reliable::on_packet(const Header& h, const Address& from) {
    // an ACK: stop waiting for that seq
    if (h.type == T_ACK) {
        for (size_t i = 0; i < pending.size(); i++) {
            if (pending[i].channel == h.channel && pending[i].seq == h.ack) {
                Pending done = pending[i];
                pending.erase(pending.begin() + i);
                on_acked(done);
                break;
            }
        }
        return false;
    }

    // data: always ACK it
    Header ack;
    ack.type = T_ACK;
    ack.channel = h.channel;
    ack.sender = my_id;
    ack.ack = h.seq;
    sock.send_to(pack(ack, {}), from);

    // new or duplicate?
    auto key = make_tuple(h.sender, h.channel, h.seq);
    if (seen.count(key)) {
        cerr << "duplicate seq=" << h.seq << " from " << addr_text(from) << ", ACK sent again" << endl;
        return false;
    }
    seen.insert(key);
    return true;
}

vector<Pending> Reliable::tick(uint64_t now) {
    vector<Pending> gave_up;
    for (size_t i = 0; i < pending.size();) {
        Pending& p = pending[i];
        if (now - p.sent_at < (uint64_t)RTO_MS) {
            i++;
            continue;
        }
        if (p.tries >= MAX_TRIES) {
            Pending lost = p;
            pending.erase(pending.begin() + i);
            gave_up.push_back(lost);
            on_lost(lost);
            continue;
        }
        p.tries++;
        p.sent_at = now;
        sock.send_to(p.packet, p.to);
        cerr << "timeout: resend seq=" << p.seq << " to " << addr_text(p.to) << " (try " << p.tries << ")" << endl;
        i++;
    }
    return gave_up;
}

void Reliable::forget(const Address& to) {
    for (size_t i = 0; i < pending.size();) {
        if (pending[i].to.ip == to.ip && pending[i].to.port == to.port) {
            Pending lost = pending[i];
            pending.erase(pending.begin() + i);
            on_lost(lost);
        } else {
            i++;
        }
    }
}

size_t Reliable::waiting_on(uint8_t channel) const {
    size_t n = 0;
    for (const Pending& p : pending)
        if (p.channel == channel)
            n++;
    return n;
}