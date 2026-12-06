#pragma once
#include <cstdint>
#include <map>
#include <string>
using namespace std;

// Just enough JSON for our app <-> engine lines: one flat object per line,
// like {"cmd":"send_group","id":"m1","text":"hi"}.
// Every value is kept as text: "hi" -> hi, 42 -> 42, true -> true.
bool parse_json_line(const string& line, map<string, string>& out);

// Build one event line, e.g. Event("sent").str("id", "m1").line()
//   -> {"event":"sent","id":"m1"}
class Event {
public:
    explicit Event(const string& name);
    Event& str(const string& key, const string& value);
    Event& num(const string& key, long long value);
    Event& flag(const string& key, bool value);
    string line() const;

private:
    string text;
};

string json_escape(const string& s);

// 0x1a2b3c4d -> "1a2b3c4d"
string hex8(uint32_t id);