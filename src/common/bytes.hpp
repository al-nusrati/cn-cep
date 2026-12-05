#pragma once
#include <cstdint>
#include <stdexcept>
#include <vector>
using namespace std;

// Numbers go out biggest byte first (network order).
class ByteWriter {
public:
    vector<uint8_t> buf;

    void put_u8(uint8_t v);
    void put_u16(uint16_t v);
    void put_u32(uint32_t v);
    void put_u64(uint64_t v);
};

class ByteReader {
public:
    ByteReader(const vector<uint8_t>& data) : data(data) {}

    uint8_t  get_u8();
    uint16_t get_u16();
    uint32_t get_u32();
    uint64_t get_u64();

    size_t left() const { return data.size() - pos; }

private:
    const vector<uint8_t>& data;
    size_t pos = 0;

    void need(size_t n);
};