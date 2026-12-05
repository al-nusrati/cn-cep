#pragma once
#include <deque>
#include <mutex>
#include <string>
#include "app/json.hpp"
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

    void read_stdin();
    void handle_command(const string& line);
    void handle_packet(const Header& h, const vector<uint8_t>& payload, const Address& from);
    void start_quit();
    void emit(const Event& e);
};