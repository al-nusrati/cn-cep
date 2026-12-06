#include "storage/manifest.hpp"
#include "storage/chunker.hpp"
#include "storage/hash.hpp"
#include "common/bytes.hpp"

static void put_text(ByteWriter& w, const string& s) {
    for (char c : s)
        w.put_u8(c);
}

static string get_text(ByteReader& r, size_t n) {
    string s;
    for (size_t i = 0; i < n; i++)
        s += (char)r.get_u8();
    return s;
}

Manifest make_manifest(const string& path) {
    Manifest m;

    // name = the part after the last slash
    size_t cut = path.find_last_of("/\\");
    m.name = (cut == string::npos) ? path : path.substr(cut + 1);

    vector<uint8_t> all;
    for (const auto& chunk : split_file(path)) {
        m.chunk_hashes.push_back(sha256_hex(chunk));
        all.insert(all.end(), chunk.begin(), chunk.end());
    }
    m.size = all.size();
    m.file_hash = sha256_hex(all);
    return m;
}

// name_len(2) name  size(8)  file_hash(64)  count(4)  chunk_hash(64) x count
vector<uint8_t> manifest_to_bytes(const Manifest& m) {
    ByteWriter w;
    w.put_u16(m.name.size());
    put_text(w, m.name);
    w.put_u64(m.size);
    put_text(w, m.file_hash);
    w.put_u32(m.chunk_hashes.size());
    for (const string& h : m.chunk_hashes)
        put_text(w, h);
    return w.buf;
}

Manifest manifest_from_bytes(const vector<uint8_t>& data) {
    ByteReader r(data);
    Manifest m;

    uint16_t name_len = r.get_u16();
    m.name = get_text(r, name_len);
    m.size = r.get_u64();
    m.file_hash = get_text(r, 64);

    uint32_t count = r.get_u32();
    for (uint32_t i = 0; i < count; i++)
        m.chunk_hashes.push_back(get_text(r, 64));
    return m;
}