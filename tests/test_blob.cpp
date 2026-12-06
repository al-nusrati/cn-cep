#include <cassert>
#include <iostream>
#include "core/blob.hpp"
#include "core/files.hpp"
using namespace std;

vector<uint8_t> sample(size_t n) {
    vector<uint8_t> v(n);
    for (size_t i = 0; i < n; i++)
        v[i] = i * 7 % 251;
    return v;
}

int main() {
    // a 64 KiB chunk becomes 55 pieces, each fits in one packet
    vector<uint8_t> chunk = sample(65536);
    auto pieces = make_pieces(KIND_STORE, 9, chunk);
    assert(pieces.size() == 55);
    for (auto& p : pieces)
        assert(p.size() + 28 <= 1400);

    // pieces in reverse order, with every piece sent twice: the blob comes back exactly once
    Assembler a;
    uint8_t kind = 0;
    vector<uint8_t> out;
    int finished = 0;
    for (int i = pieces.size() - 1; i >= 0; i--) {
        for (int twice = 0; twice < 2; twice++) {
            Piece p;
            assert(read_piece(pieces[i], p));
            if (a.add(0xAA, p, kind, out))
                finished++;
        }
    }
    assert(finished == 1 && kind == KIND_STORE && out == chunk);

    // two senders may use the same blob id without mixing up
    auto pa = make_pieces(KIND_STORE, 1, sample(3000));
    auto pb = make_pieces(KIND_FILE, 1, sample(2500));
    Piece p;
    assert(pa.size() == 3 && pb.size() == 3);
    for (size_t i = 0; i < 2; i++) {
        assert(read_piece(pa[i], p) && !a.add(1, p, kind, out));
        assert(read_piece(pb[i], p) && !a.add(2, p, kind, out));
    }
    assert(read_piece(pb[2], p) && a.add(2, p, kind, out));
    assert(kind == KIND_FILE && out == sample(2500));
    assert(read_piece(pa[2], p) && a.add(1, p, kind, out));
    assert(kind == KIND_STORE && out == sample(3000));

    // empty blob: one piece, done at once
    auto empty = make_pieces(KIND_FILE, 5, {});
    assert(empty.size() == 1 && read_piece(empty[0], p) && a.add(3, p, kind, out) && out.empty());

    // a peer that leaves halfway: its half-built blob is dropped
    assert(read_piece(pieces[0], p) && !a.add(4, p, kind, out));
    a.drop_sender(4);
    for (size_t i = 1; i < pieces.size(); i++) {
        assert(read_piece(pieces[i], p));
        assert(!a.add(4, p, kind, out));   // piece 0 is gone, so it never finishes
    }

    // broken pieces are rejected
    vector<uint8_t> bad = pieces[1];
    bad.pop_back();
    assert(!read_piece(bad, p));                   // wrong length for its place
    assert(!read_piece(vector<uint8_t>(5, 0), p)); // too short for the piece header

    // file info round trip
    FileInfo f;
    f.m.name = "notes.pdf";
    f.m.size = 150000;
    f.m.file_hash = string(64, 'a');
    f.m.chunk_hashes = {string(64, 'b'), string(64, 'c'), string(64, 'd')};
    f.owner = 0x11;
    f.holders = {{0x22, 0x33}, {0x33}, {}};
    FileInfo g = file_info_from_bytes(file_info_to_bytes(f));
    assert(g.m.name == f.m.name && g.m.size == f.m.size && g.m.file_hash == f.m.file_hash);
    assert(g.m.chunk_hashes == f.m.chunk_hashes && g.owner == 0x11 && g.holders == f.holders);
    vector<uint8_t> cut = file_info_to_bytes(f);
    cut.pop_back();
    bool threw = false;
    try {
        file_info_from_bytes(cut);
    } catch (const exception&) {
        threw = true;
    }
    assert(threw);

    cout << "all blob tests passed" << endl;
    return 0;
}