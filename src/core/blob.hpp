#pragma once
#include <cstdint>
#include <map>
#include <utility>
#include <vector>
using namespace std;

// A "blob" is any data bigger than one packet (a 64 KiB chunk, a file announcement).
// It is cut into pieces; each piece is one reliable packet on channel CH_FILE.
// piece payload: kind(1)  blob_id(4)  total(4)  offset(4)  data(up to PIECE_DATA)

const uint8_t T_PIECE = 0x30;
const size_t PIECE_DATA = 1200;          // 13 + 1200 + 28 header = 1241 bytes, under 1400
const uint32_t MAX_BLOB = 16 * 1024 * 1024;

// what a blob is for
const uint8_t KIND_STORE = 1;   // "please keep this chunk"
const uint8_t KIND_FILE = 2;    // "a new file is shared" (manifest + who keeps each chunk)
const uint8_t KIND_CHUNK = 3;   // "here is the chunk you asked for"

// single-packet requests on CH_FILE (payload: the 64-character chunk hash)
const uint8_t T_GET = 0x31;       // "send me this chunk"
const uint8_t T_MISSING = 0x32;   // "I do not have it (yet)"

struct Piece {
    uint8_t kind = 0;
    uint32_t blob = 0;
    uint32_t total = 0;
    uint32_t offset = 0;
    vector<uint8_t> data;
};

// the piece that starts at this offset (offset is a multiple of PIECE_DATA)
vector<uint8_t> make_piece(uint8_t kind, uint32_t blob, const vector<uint8_t>& data, size_t offset);
vector<vector<uint8_t>> make_pieces(uint8_t kind, uint32_t blob, const vector<uint8_t>& data);
bool read_piece(const vector<uint8_t>& payload, Piece& p);

// Puts pieces back together. One partly built blob per (sender, blob id).
class Assembler {
public:
    // true when this piece finished a blob; then kind and data are filled in
    bool add(uint32_t sender, const Piece& p, uint8_t& kind, vector<uint8_t>& data);

    // a peer left: forget its half-built blobs
    void drop_sender(uint32_t sender);

private:
    struct Part {
        uint8_t kind = 0;
        vector<uint8_t> data;
        vector<bool> have;   // one flag per piece
        size_t missing = 0;
    };
    map<pair<uint32_t, uint32_t>, Part> parts;
};