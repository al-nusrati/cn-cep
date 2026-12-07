#pragma once
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include "app/json.hpp"
#include "core/blob.hpp"
#include "core/chat.hpp"
#include "core/files.hpp"
#include "core/membership.hpp"
#include "net/reliable.hpp"
#include "net/udp.hpp"
using namespace std;

// The peer engine: the network on one side, the app on the other.
//  - the app writes one JSON command per line to our stdin
//  - we write one JSON event per line to stdout
//  - logs go to stderr, so stdout carries only events
class Engine {
public:
    Engine(const string& name, uint16_t port);

    void join(const string& contact);   // "ip:port" of any running peer
    void run();                         // runs until the app says quit

private:
    string name;
    uint32_t my_id;
    UdpSocket sock;
    Reliable rel;
    Membership mem;

    bool quitting = false;
    uint64_t quit_at = 0;

    // lines from stdin; filled by the reader thread, emptied by run()
    mutex input_lock;
    deque<string> input;
    bool input_closed = false;

    // our chat messages still waiting for ACKs, so we can report "delivered"
    struct OutMessage {
        int waiting = 0;      // receivers that have not ACKed yet
        bool failed = false;  // some receiver never ACKed
    };
    map<string, OutMessage> outbox;    // app's message id -> message
    map<uint32_t, string> chat_seqs;   // our seq on CH_CHAT -> app's message id

    // files
    map<string, vector<uint8_t>> store;   // chunks we keep: chunk hash -> bytes
    map<string, FileInfo> files;          // every shared file we know: file id -> info
    Assembler assembler;                  // half-received blobs
    uint32_t next_blob = 1;

    // blobs waiting to be sent. A chunk is not copied into the queue: we keep only its
    // hash and cut the next piece from the store when it is its turn.
    struct OutBlob {
        uint32_t peer;
        Address to;
        uint8_t kind;
        uint32_t blob;
        string chunk_hash;       // a chunk from the store, or ...
        vector<uint8_t> data;    // ... small data carried here (a file announcement)
        size_t offset = 0;       // next piece to send
    };
    deque<OutBlob> file_queue;
    static const size_t FILE_WINDOW = 64;                    // file pieces on the network at once
    static const uint64_t MAX_SHARE = 200ull * 1024 * 1024;  // chunks live in memory, so files are capped

    // downloads in progress
    struct Download {
        string save_to;
        FileInfo info;
        vector<vector<uint8_t>> data;                 // the chunks we have so far
        vector<bool> have;
        size_t done = 0;
        vector<vector<uint32_t>> sources;             // per chunk: its holders, then the owner
        vector<size_t> next;                          // per chunk: which source to ask next
        map<size_t, pair<uint32_t, uint64_t>> asking; // chunk -> (peer asked, when)
    };
    map<string, Download> downloads;                  // file id -> download
    static const size_t ASK_AT_ONCE = 4;              // chunks asked for at the same time
    static const uint64_t CHUNK_TIMEOUT_MS = 15000;   // backstop if a source goes quiet

    void read_stdin();
    void handle_command(const string& line);
    void handle_packet(const Header& h, const vector<uint8_t>& payload, const Address& from);
    void send_chat(const string& id, bool dm, const string& to, const string& text);
    void chat_packet_done(const Pending& p, bool ok);
    void share_file(const string& path);
    void send_blob(const Member& to, uint8_t kind, const vector<uint8_t>& data);
    void send_chunk(const Member& to, uint8_t kind, const string& hash);
    void pump_files();
    void handle_blob(uint8_t kind, const vector<uint8_t>& data, uint32_t sender);
    void emit_file_added(const FileInfo& f);
    void start_download(const string& file_id, const string& save_to);
    void tick_downloads();
    void got_chunk(const vector<uint8_t>& data, uint32_t sender);
    void source_failed(Download& d, const string& file_id, size_t chunk, uint32_t peer, bool report);
    void finish_download(const string& file_id);
    void start_quit();
    void emit(const Event& e);
};