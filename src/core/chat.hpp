#pragma once
#include <cstdint>
#include <string>
#include <vector>
using namespace std;

const uint8_t T_CHAT = 0x20;          // a chat message, on channel CH_CHAT
const size_t MAX_TEXT = 1300;         // bytes; one message fits in one packet

// payload: dm(1)  time(8)  text_len(2)  text
vector<uint8_t> chat_payload(bool dm, uint64_t time, const string& text);
bool read_chat(const vector<uint8_t>& payload, bool& dm, uint64_t& time, string& text);

// seconds since 1970, for the "time" field
uint64_t unix_time();