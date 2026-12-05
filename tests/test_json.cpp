#include <cassert>
#include <iostream>
#include "app/json.hpp"
using namespace std;

int main() {
    map<string, string> m;

    // what the Java app sends (Gson, no spaces)
    assert(parse_json_line("{\"cmd\":\"send_dm\",\"id\":\"m1\",\"to\":\"0a1b2c3d\",\"text\":\"hi\"}", m));
    assert(m["cmd"] == "send_dm" && m["id"] == "m1" && m["to"] == "0a1b2c3d" && m["text"] == "hi");

    // typed by hand, with spaces, numbers and true/false
    assert(parse_json_line("  { \"cmd\" : \"x\" , \"n\" : 42 , \"ok\" : true }  ", m));
    assert(m["cmd"] == "x" && m["n"] == "42" && m["ok"] == "true");

    // escapes: quote, backslash (Windows paths), new line, \u00e9 = é, emoji pair
    assert(parse_json_line(R"({"path":"C:\\Users\\a \"b\".txt","t":"line1\nline2","e":"caf\u00e9","s":"\ud83d\ude00"})", m));
    assert(m["path"] == "C:\\Users\\a \"b\".txt");
    assert(m["t"] == "line1\nline2");
    assert(m["e"] == "caf\xC3\xA9");
    assert(m["s"] == "\xF0\x9F\x98\x80");

    // raw UTF-8 (Urdu) passes through
    assert(parse_json_line("{\"text\":\"\xD8\xB3\xD9\x84\xD8\xA7\xD9\x85\"}", m));
    assert(m["text"] == "\xD8\xB3\xD9\x84\xD8\xA7\xD9\x85");

    // empty object is fine; broken lines are rejected
    assert(parse_json_line("{}", m) && m.empty());
    assert(!parse_json_line("", m));
    assert(!parse_json_line("hello", m));
    assert(!parse_json_line("{\"cmd\":\"x\"", m));
    assert(!parse_json_line("{\"cmd\":\"x}", m));
    assert(!parse_json_line("{\"cmd\" \"x\"}", m));

    // writing events
    assert(Event("sent").str("id", "m1").line() == "{\"event\":\"sent\",\"id\":\"m1\"}");
    assert(Event("progress").num("done", 3).flag("ok", false).line() ==
           "{\"event\":\"progress\",\"done\":3,\"ok\":false}");
    assert(Event("message").str("text", "a \"b\"\n").line() ==
           "{\"event\":\"message\",\"text\":\"a \\\"b\\\"\\n\"}");

    // what we write, we can read back
    string tricky = "C:\\x\\\"y\"\ttab \xD8\xB3";
    assert(parse_json_line(Event("e").str("v", tricky).line(), m) && m["v"] == tricky);

    assert(hex8(0x1a2b3c4d) == "1a2b3c4d" && hex8(0xff) == "000000ff");

    cout << "all json tests passed" << endl;
    return 0;
}