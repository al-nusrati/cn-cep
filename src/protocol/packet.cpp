#include "protocol/packet.hpp"
#include "common/bytes.hpp"
#include "common/crc32.hpp"

// The checksum lives at bytes 24..27 of the header.
static void put_crc(vector<uint8_t>& p, uint32_t crc) {
    p[24] = crc >> 24;
    p[25] = crc >> 16;
    p[26] = crc >> 8;
    p[27] = crc;
}

vector<uint8_t> pack(const Header& h, const vector<uint8_t>& payload) {
    if (HEADER_SIZE + payload.size() > MAX_PACKET)
        throw runtime_error("payload too big");

    ByteWriter w;
    w.put_u16(MAGIC);
    w.put_u8(VERSION);
    w.put_u8(h.type);
    w.put_u8(h.flags);
    w.put_u8(h.channel);
    w.put_u32(h.sender);
    w.put_u32(h.seq);
    w.put_u32(h.ack);
    w.put_u32(h.sack);
    w.put_u16(payload.size());
    w.put_u32(0);    // checksum, filled in below

    w.buf.insert(w.buf.end(), payload.begin(), payload.end());
    put_crc(w.buf, crc32(w.buf));
    return w.buf;
}

bool unpack(const vector<uint8_t>& packet, Header& h, vector<uint8_t>& payload) {
    if (packet.size() < HEADER_SIZE || packet.size() > MAX_PACKET)
        return false;

    ByteReader r(packet);
    if (r.get_u16() != MAGIC) return false;
    if (r.get_u8() != VERSION) return false;
    h.type = r.get_u8();
    h.flags = r.get_u8();
    h.channel = r.get_u8();
    h.sender = r.get_u32();
    h.seq = r.get_u32();
    h.ack = r.get_u32();
    h.sack = r.get_u32();
    uint16_t len = r.get_u16();
    uint32_t crc = r.get_u32();

    if (len != packet.size() - HEADER_SIZE)
        return false;

    // checksum was computed with its own field set to 0
    vector<uint8_t> copy = packet;
    put_crc(copy, 0);
    if (crc32(copy) != crc)
        return false;

    payload.assign(packet.begin() + HEADER_SIZE, packet.end());
    return true;
}