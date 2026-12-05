#include "core/engine.hpp"
#include <iostream>
#include <random>
#include <thread>

static uint32_t random_id() {
    random_device rd;
    return rd();
}

Engine::Engine(const string& name, uint16_t port)
    : name(name), my_id(random_id()), sock(port), rel(sock, my_id), mem(rel, my_id, name) {
    mem.on_join = [this](const Member& m) {
        emit(Event("peer_joined").str("id", hex8(m.id)).str("name", m.name));
    };
    mem.on_left = [this](const Member& m, const string& why) {
        emit(Event("peer_left").str("id", hex8(m.id)).str("reason", why));
    };
    cerr << name << " (" << hex8(my_id) << ") on port " << sock.port() << endl;
}

void Engine::join(const string& contact) {
    size_t colon = contact.find(':');
    if (colon == string::npos)
        throw runtime_error("--join needs ip:port");
    mem.join(make_address(contact.substr(0, colon), stoi(contact.substr(colon + 1))), now_ms());
}

void Engine::emit(const Event& e) {
    cout << e.line() << "\n" << flush;
}

// runs on its own thread: getline() blocks, so it cannot sit in the main loop
void Engine::read_stdin() {
    string line;
    while (getline(cin, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty())
            continue;
        lock_guard<mutex> guard(input_lock);
        input.push_back(line);
    }
    lock_guard<mutex> guard(input_lock);
    input_closed = true;   // the app closed our stdin: treat it like quit
}

void Engine::handle_command(const string& line) {
    map<string, string> c;
    if (!parse_json_line(line, c)) {
        emit(Event("error").str("text", "bad command: " + line));
        return;
    }
    string cmd = c["cmd"];
    if (cmd == "quit")
        start_quit();
    else if (cmd == "send_group" || cmd == "send_dm" || cmd == "share_file" || cmd == "download")
        emit(Event("error").str("text", cmd + " is not ready yet"));
    else
        emit(Event("error").str("text", "unknown command: " + cmd));
}

void Engine::handle_packet(const Header& h, const vector<uint8_t>& payload, const Address& from) {
    if (h.channel == CH_CONTROL)
        mem.on_control(h, payload, from, now_ms());
}

void Engine::start_quit() {
    if (quitting)
        return;
    quitting = true;
    quit_at = now_ms();
    mem.leave(quit_at);   // tell everyone; we wait below for their ACKs
    cerr << "leaving" << endl;
}

void Engine::run() {
    emit(Event("ready").str("my_id", hex8(my_id)).str("name", name));
    thread(&Engine::read_stdin, this).detach();

    vector<uint8_t> buf;   // the one receive buffer, reused for every packet
    Address from;
    Header h;
    vector<uint8_t> payload;

    while (true) {
        // 1. commands from the app
        deque<string> lines;
        bool closed;
        {
            lock_guard<mutex> guard(input_lock);
            lines.swap(input);
            closed = input_closed;
        }
        for (const string& line : lines)
            handle_command(line);
        if (closed)
            start_quit();

        // 2. packets: wait up to 20 ms for the first, then take what is already there
        int wait = 20;
        for (int n = 0; n < 200 && sock.receive(buf, from, wait); n++) {
            wait = 0;
            if (unpack(buf, h, payload) && rel.on_packet(h, from))
                handle_packet(h, payload, from);
        }

        // 3. timers: resends, dead peers, pings
        for (const Pending& p : rel.tick(now_ms()))
            mem.on_gave_up(p, now_ms());
        if (!quitting)
            mem.tick(now_ms());

        // 4. leaving: stop once our LEFT messages are ACKed, or after 1 second
        if (quitting && (rel.waiting() == 0 || now_ms() - quit_at > 1000))
            return;
    }
}