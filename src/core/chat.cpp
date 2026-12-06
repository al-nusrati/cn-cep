#include "core/chat.hpp"
#include <chrono>
#include "common/bytes.hpp"

vector<uint8_t> chat_payload(bool dm, uint64_t time, const string& text) {
    ByteWriter w;
    w.put_u8(dm ? 1 : 0);
    w.put_u64(time);
    w.put_u16(text.size());
    for (char c : text)
        w.put_u8(c);
    return w.buf;
}

bool read_chat(const vector<uint8_t>& payload, bool& dm, uint64_t& time, string& text) {
    try {
        ByteReader r(payload);
        dm = r.get_u8() == 1;
        time = r.get_u64();
        uint16_t n = r.get_u16();
        text.clear();
        for (int i = 0; i < n; i++)
            text += (char)r.get_u8();
        return r.left() == 0;
    } catch (const exception&) {
        return false;   // too short
    }
}

uint64_t unix_time() {
    using namespace chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}