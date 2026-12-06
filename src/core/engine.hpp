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

    // file pieces waiting to be sent; at most FILE_WINDOW are on the network at once
    struct OutPiece {
        uint32_t peer;
        Address to;
        vector<uint8_t> payload;
    };
    deque<OutPiece> file_queue;
    static const size_t FILE_WINDOW = 64;

    void read_stdin();
    void handle_command(const string& line);
    void handle_packet(const Header& h, const vector<uint8_t>& payload, const Address& from);
    void send_chat(const string& id, bool dm, const string& to, const string& text);
    void chat_packet_done(const Pending& p, bool ok);
    void share_file(const string& path);
    void send_blob(const Member& to, uint8_t kind, const vector<uint8_t>& data);
    void pump_files();
    void handle_blob(uint8_t kind, const vector<uint8_t>& data, uint32_t sender);
    void emit_file_added(const FileInfo& f);
    void start_quit();
    void emit(const Event& e);
};