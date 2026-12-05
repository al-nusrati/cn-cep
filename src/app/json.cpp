#include "app/json.hpp"
#include <cstdio>

// ---- reading ----

static void skip_spaces(const string& s, size_t& i) {
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n'))
        i++;
}

// add one Unicode code point to a string as UTF-8
static void put_utf8(string& out, uint32_t c) {
    if (c < 0x80) {
        out += (char)c;
    } else if (c < 0x800) {
        out += (char)(0xC0 | (c >> 6));
        out += (char)(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
        out += (char)(0xE0 | (c >> 12));
        out += (char)(0x80 | ((c >> 6) & 0x3F));
        out += (char)(0x80 | (c & 0x3F));
    } else {
        out += (char)(0xF0 | (c >> 18));
        out += (char)(0x80 | ((c >> 12) & 0x3F));
        out += (char)(0x80 | ((c >> 6) & 0x3F));
        out += (char)(0x80 | (c & 0x3F));
    }
}

static bool read_hex4(const string& s, size_t i, uint32_t& v) {
    if (i + 4 > s.size())
        return false;
    v = 0;
    for (size_t k = i; k < i + 4; k++) {
        char c = s[k];
        v <<= 4;
        if (c >= '0' && c <= '9') v |= c - '0';
        else if (c >= 'a' && c <= 'f') v |= c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') v |= c - 'A' + 10;
        else return false;
    }
    return true;
}

// reads "..." starting at s[i] == '"'; leaves i just after the closing quote
static bool read_string(const string& s, size_t& i, string& out) {
    if (i >= s.size() || s[i] != '"')
        return false;
    i++;
    out.clear();
    while (i < s.size()) {
        char c = s[i++];
        if (c == '"')
            return true;
        if (c != '\\') {
            out += c;
            continue;
        }
        if (i >= s.size())
            return false;
        char e = s[i++];
        if (e == 'n') out += '\n';
        else if (e == 't') out += '\t';
        else if (e == 'r') out += '\r';
        else if (e == 'b') out += '\b';
        else if (e == 'f') out += '\f';
        else if (e == 'u') {
            uint32_t c1;
            if (!read_hex4(s, i, c1))
                return false;
            i += 4;
            // a pair like \ud83d\ude00 is one character (emoji)
            if (c1 >= 0xD800 && c1 <= 0xDBFF && i + 6 <= s.size() && s[i] == '\\' && s[i + 1] == 'u') {
                uint32_t c2;
                if (read_hex4(s, i + 2, c2) && c2 >= 0xDC00 && c2 <= 0xDFFF) {
                    c1 = 0x10000 + ((c1 - 0xD800) << 10) + (c2 - 0xDC00);
                    i += 6;
                }
            }
            put_utf8(out, c1);
        } else {
            out += e;   // \" \\ \/
        }
    }
    return false;   // no closing quote
}

bool parse_json_line(const string& line, map<string, string>& out) {
    out.clear();
    size_t i = 0;
    skip_spaces(line, i);
    if (i >= line.size() || line[i] != '{')
        return false;
    i++;
    skip_spaces(line, i);
    if (i < line.size() && line[i] == '}')
        return true;

    while (i < line.size()) {
        string key, value;
        skip_spaces(line, i);
        if (!read_string(line, i, key))
            return false;
        skip_spaces(line, i);
        if (i >= line.size() || line[i] != ':')
            return false;
        i++;
        skip_spaces(line, i);

        if (i < line.size() && line[i] == '"') {
            if (!read_string(line, i, value))
                return false;
        } else {
            // number, true, false or null: take everything up to , or }
            while (i < line.size() && line[i] != ',' && line[i] != '}')
                value += line[i++];
            while (!value.empty() && value.back() == ' ')
                value.pop_back();
            if (value.empty())
                return false;
        }
        out[key] = value;

        skip_spaces(line, i);
        if (i < line.size() && line[i] == ',') {
            i++;
            continue;
        }
        if (i < line.size() && line[i] == '}')
            return true;
        return false;
    }
    return false;
}

// ---- writing ----

string json_escape(const string& s) {
    string out;
    for (unsigned char c : s) {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else if (c < 0x20) {
            char buf[8];
            snprintf(buf, sizeof(buf), "\\u%04x", c);
            out += buf;
        } else {
            out += (char)c;   // UTF-8 bytes pass through as they are
        }
    }
    return out;
}

Event::Event(const string& name) {
    text = "{\"event\":\"" + json_escape(name) + "\"";
}

Event& Event::str(const string& key, const string& value) {
    text += ",\"" + key + "\":\"" + json_escape(value) + "\"";
    return *this;
}

Event& Event::num(const string& key, long long value) {
    text += ",\"" + key + "\":" + to_string(value);
    return *this;
}

Event& Event::flag(const string& key, bool value) {
    text += ",\"" + key + "\":" + (value ? "true" : "false");
    return *this;
}

string Event::line() const {
    return text + "}";
}

string hex8(uint32_t id) {
    char buf[9];
    snprintf(buf, sizeof(buf), "%08x", id);
    return buf;
}