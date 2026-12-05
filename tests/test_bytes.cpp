#include "common/bytes.hpp"
#include <cassert>
#include <iostream>

int main() {
    ByteWriter w;
    w.put_u8(0xAB);
    w.put_u16(0x1234);
    w.put_u32(0xDEADBEEF);
    w.put_u64(0x0102030405060708);

    // biggest byte first
    assert(w.buf.size() == 15);
    assert(w.buf[1] == 0x12 && w.buf[2] == 0x34);
    assert(w.buf[3] == 0xDE && w.buf[6] == 0xEF);
    assert(w.buf[7] == 0x01 && w.buf[14] == 0x08);

    // read back the same numbers
    ByteReader r(w.buf);
    assert(r.get_u8() == 0xAB);
    assert(r.get_u16() == 0x1234);
    assert(r.get_u32() == 0xDEADBEEF);
    assert(r.get_u64() == 0x0102030405060708);
    assert(r.left() == 0);

    // too few bytes: must throw and not move
    vector<uint8_t> two = {0x00, 0x01};
    ByteReader r2(two);
    bool threw = false;
    try { r2.get_u32(); } catch (runtime_error&) { threw = true; }
    assert(threw);
    assert(r2.left() == 2);

    cout << "all bytes tests passed" << endl;
}