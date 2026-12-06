#include "core/files.hpp"
#include <stdexcept>
#include "common/bytes.hpp"

vector<uint8_t> file_info_to_bytes(const FileInfo& f) {
    vector<uint8_t> man = manifest_to_bytes(f.m);
    ByteWriter w;
    w.put_u32(man.size());
    w.buf.insert(w.buf.end(), man.begin(), man.end());
    w.put_u32(f.owner);
    for (const auto& h : f.holders) {
        w.put_u8(h.size());
        for (uint32_t id : h)
            w.put_u32(id);
    }
    return w.buf;
}

FileInfo file_info_from_bytes(const vector<uint8_t>& data) {
    ByteReader r(data);
    FileInfo f;
    uint32_t n = r.get_u32();
    if (n > r.left())
        throw runtime_error("file info too short");
    vector<uint8_t> man(data.begin() + 4, data.begin() + 4 + n);
    for (uint32_t i = 0; i < n; i++)
        r.get_u8();   // step over the manifest bytes
    f.m = manifest_from_bytes(man);
    f.owner = r.get_u32();
    for (size_t i = 0; i < f.m.chunk_hashes.size(); i++) {
        vector<uint32_t> h(r.get_u8());
        for (auto& id : h)
            id = r.get_u32();
        f.holders.push_back(h);
    }
    if (r.left() != 0)
        throw runtime_error("file info has extra bytes");
    return f;
}