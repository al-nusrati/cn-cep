#include <cassert>
#include <iostream>
#include "core/chat.hpp"
using namespace std;

int main() {
    bool dm;
    uint64_t time;
    string text;

    // round trip, group and DM, with Urdu text and a quote
    string urdu = "\xD8\xB3\xD9\x84\xD8\xA7\xD9\x85 \"hi\"";
    assert(read_chat(chat_payload(false, 1765000000, urdu), dm, time, text));
    assert(!dm && time == 1765000000 && text == urdu);
    assert(read_chat(chat_payload(true, 5, "x"), dm, time, text) && dm && text == "x");

    // empty text is allowed
    assert(read_chat(chat_payload(false, 1, ""), dm, time, text) && text.empty());

    // the longest text still fits in one packet with the 28-byte header
    string longest(MAX_TEXT, 'a');
    assert(chat_payload(false, 1, longest).size() + 28 <= 1400);

    // short or padded payloads are rejected
    vector<uint8_t> p = chat_payload(false, 1, "hello");
    vector<uint8_t> cut(p.begin(), p.end() - 1);
    assert(!read_chat(cut, dm, time, text));
    p.push_back(0);
    assert(!read_chat(p, dm, time, text));

    assert(unix_time() > 1700000000);   // a time after 2023

    cout << "all chat tests passed" << endl;
    return 0;
}