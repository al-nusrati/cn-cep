#include "common/bytes.hpp"

void ByteWriter::put_u8(uint8_t v) {
    buf.push_back(v);
}

void ByteWriter::put_u16(uint16_t v) {
    buf.push_back(v >> 8);
    buf.push_back(v & 0xFF);
}

void ByteWriter::put_u32(uint32_t v) {
    put_u16(v >> 16);
    put_u16(v & 0xFFFF);
}

void ByteWriter::put_u64(uint64_t v) {
    put_u32(v >> 32);
    put_u32(v & 0xFFFFFFFF);
}

void ByteReader::need(size_t n) {
    if (left() < n)
        throw runtime_error("packet too short");
}

uint8_t ByteReader::get_u8() {
    need(1);
    return data[pos++];
}

uint16_t ByteReader::get_u16() {
    need(2);
    uint16_t v = (data[pos] << 8) | data[pos + 1];
    pos += 2;
    return v;
}

uint32_t ByteReader::get_u32() {
    need(4);
    uint32_t hi = get_u16();
    return (hi << 16) | get_u16();
}

uint64_t ByteReader::get_u64() {
    need(8);
    uint64_t hi = get_u32();
    return (hi << 32) | get_u32();
}