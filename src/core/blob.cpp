#include "core/blob.hpp"
#include "common/bytes.hpp"

vector<uint8_t> make_piece(uint8_t kind, uint32_t blob, const vector<uint8_t>& data, size_t offset) {
    size_t n = min(PIECE_DATA, data.size() - offset);
    ByteWriter w;
    w.put_u8(kind);
    w.put_u32(blob);
    w.put_u32(data.size());
    w.put_u32(offset);
    w.buf.insert(w.buf.end(), data.begin() + offset, data.begin() + offset + n);
    return w.buf;
}

vector<vector<uint8_t>> make_pieces(uint8_t kind, uint32_t blob, const vector<uint8_t>& data) {
    vector<vector<uint8_t>> out;
    size_t offset = 0;
    do {
        out.push_back(make_piece(kind, blob, data, offset));
        offset += PIECE_DATA;
    } while (offset < data.size());   // an empty blob is still one piece
    return out;
}

bool read_piece(const vector<uint8_t>& payload, Piece& p) {
    try {
        ByteReader r(payload);
        p.kind = r.get_u8();
        p.blob = r.get_u32();
        p.total = r.get_u32();
        p.offset = r.get_u32();
        p.data.assign(payload.begin() + 13, payload.end());
    } catch (const exception&) {
        return false;
    }
    // the piece must sit exactly on a piece boundary and fit inside the blob
    if (p.total > MAX_BLOB || p.offset % PIECE_DATA != 0 || p.offset + p.data.size() > p.total)
        return false;
    if (p.data.size() != min((size_t)PIECE_DATA, (size_t)(p.total - p.offset)))
        return false;
    return true;
}

bool Assembler::add(uint32_t sender, const Piece& p, uint8_t& kind, vector<uint8_t>& data) {
    auto key = make_pair(sender, p.blob);
    auto it = parts.find(key);
    if (it == parts.end()) {
        Part part;
        part.kind = p.kind;
        part.data.resize(p.total);
        size_t count = p.total == 0 ? 1 : (p.total + PIECE_DATA - 1) / PIECE_DATA;
        part.have.assign(count, false);
        part.missing = count;
        it = parts.insert({key, part}).first;
    }

    Part& part = it->second;
    size_t index = p.offset / PIECE_DATA;
    if (p.total != part.data.size() || index >= part.have.size() || part.have[index])
        return false;   // does not match, or we already have this piece

    copy(p.data.begin(), p.data.end(), part.data.begin() + p.offset);
    part.have[index] = true;
    part.missing--;
    if (part.missing > 0)
        return false;

    kind = part.kind;
    data = part.data;
    parts.erase(it);
    return true;
}

void Assembler::drop_sender(uint32_t sender) {
    for (auto it = parts.begin(); it != parts.end();) {
        if (it->first.first == sender)
            it = parts.erase(it);
        else
            ++it;
    }
}