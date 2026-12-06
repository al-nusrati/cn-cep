#include "core/engine.hpp"
#include <iostream>
#include <random>
#include <thread>
#include "storage/chunker.hpp"
#include "storage/hash.hpp"
#include "storage/placement.hpp"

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
        // stop sending file pieces to it, and forget its half-sent blobs
        deque<OutPiece> keep;
        for (OutPiece& o : file_queue)
            if (o.peer != m.id)
                keep.push_back(o);
        file_queue.swap(keep);
        assembler.drop_sender(m.id);
    };
    rel.on_acked = [this](const Pending& p) { chat_packet_done(p, true); };
    rel.on_lost = [this](const Pending& p) { chat_packet_done(p, false); };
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
    else if (cmd == "send_group")
        send_chat(c["id"], false, "", c["text"]);
    else if (cmd == "send_dm")
        send_chat(c["id"], true, c["to"], c["text"]);
    else if (cmd == "share_file")
        share_file(c["path"]);
    else if (cmd == "download")
        emit(Event("error").str("text", cmd + " is not ready yet"));
    else
        emit(Event("error").str("text", "unknown command: " + cmd));
}

void Engine::handle_packet(const Header& h, const vector<uint8_t>& payload, const Address& from) {
    if (h.channel == CH_CONTROL) {
        mem.on_control(h, payload, from, now_ms());
    } else if (h.channel == CH_CHAT && h.type == T_CHAT) {
        bool dm;
        uint64_t time;
        string text;
        if (read_chat(payload, dm, time, text))
            emit(Event("message").str("from", hex8(h.sender)).flag("dm", dm)
                     .str("text", text).num("time", (long long)time));
        else
            cerr << "bad chat packet from " << addr_text(from) << endl;
    } else if (h.channel == CH_FILE && h.type == T_PIECE) {
        Piece p;
        uint8_t kind;
        vector<uint8_t> data;
        if (!read_piece(payload, p))
            cerr << "bad file piece from " << addr_text(from) << endl;
        else if (assembler.add(h.sender, p, kind, data))
            handle_blob(kind, data, h.sender);
    }
}

// ---- files ----

void Engine::emit_file_added(const FileInfo& f) {
    emit(Event("file_added").str("file_id", f.m.file_hash).str("name", f.m.name)
             .num("size", (long long)f.m.size).str("owner", hex8(f.owner)));
}

// Share a file: cut it into chunks, give each chunk to 2 other peers
// (rendezvous placement), keep every chunk ourselves, then tell everyone.
void Engine::share_file(const string& path) {
    FileInfo f;
    vector<vector<uint8_t>> chunks;
    try {
        f.m = make_manifest(path);
        chunks = split_file(path);
    } catch (const exception& e) {
        emit(Event("error").str("text", string("cannot share: ") + e.what()));
        return;
    }
    f.owner = my_id;

    vector<uint32_t> others;
    for (auto& [id, m] : mem.members())
        others.push_back(id);

    for (size_t i = 0; i < chunks.size(); i++) {
        const string& hash = f.m.chunk_hashes[i];
        store[hash] = chunks[i];
        vector<uint32_t> holders = pick_holders(hash, others, 2);
        f.holders.push_back(holders);
        for (uint32_t id : holders)
            send_blob(mem.members().at(id), KIND_STORE, chunks[i]);
    }

    // the announcement goes after the chunks, so the copies are in place first
    files[f.m.file_hash] = f;
    vector<uint8_t> info = file_info_to_bytes(f);
    for (auto& [id, m] : mem.members())
        send_blob(m, KIND_FILE, info);

    cerr << "sharing " << f.m.name << ": " << chunks.size() << " chunks, "
         << file_queue.size() << " pieces queued" << endl;
    emit_file_added(f);
}

void Engine::send_blob(const Member& to, uint8_t kind, const vector<uint8_t>& data) {
    for (auto& piece : make_pieces(kind, next_blob, data))
        file_queue.push_back({to.id, to.addr, piece});
    next_blob++;
}

// keep at most FILE_WINDOW file pieces waiting for ACKs; send more as ACKs come back
void Engine::pump_files() {
    while (!file_queue.empty() && rel.waiting_on(CH_FILE) < FILE_WINDOW) {
        OutPiece& o = file_queue.front();
        rel.send(o.to, CH_FILE, T_PIECE, o.payload, now_ms());
        file_queue.pop_front();
    }
}

void Engine::handle_blob(uint8_t kind, const vector<uint8_t>& data, uint32_t sender) {
    if (kind == KIND_STORE) {
        string hash = sha256_hex(data);
        store[hash] = data;
        cerr << "keeping chunk " << hash.substr(0, 8) << " (" << data.size() << " bytes) for "
             << hex8(sender) << ", " << store.size() << " chunks kept" << endl;
    } else if (kind == KIND_FILE) {
        try {
            FileInfo f = file_info_from_bytes(data);
            if (!files.count(f.m.file_hash)) {
                files[f.m.file_hash] = f;
                emit_file_added(f);
            }
        } catch (const exception&) {
            cerr << "bad file announcement from " << hex8(sender) << endl;
        }
    }
}

// group message: one reliable packet to every member; DM: one packet to one member
void Engine::send_chat(const string& id, bool dm, const string& to, const string& text) {
    if (id.empty() || outbox.count(id)) {
        emit(Event("error").str("text", "every message needs a new id"));
        return;
    }
    if (text.size() > MAX_TEXT) {
        emit(Event("error").str("text", "message too long, max " + to_string(MAX_TEXT) + " bytes"));
        return;
    }

    vector<Member> targets;
    for (auto& [member_id, m] : mem.members())
        if (!dm || hex8(member_id) == to)
            targets.push_back(m);
    if (dm && targets.empty()) {
        emit(Event("error").str("text", "no peer with id " + to));
        return;
    }

    vector<uint8_t> payload = chat_payload(dm, unix_time(), text);
    for (const Member& m : targets)
        chat_seqs[rel.send(m.addr, CH_CHAT, T_CHAT, payload, now_ms())] = id;
    emit(Event("sent").str("id", id));

    if (targets.empty())   // nobody else in the group yet
        emit(Event("delivered").str("id", id));
    else
        outbox[id].waiting = targets.size();
}

// one chat packet was ACKed (ok) or lost for good (!ok)
void Engine::chat_packet_done(const Pending& p, bool ok) {
    if (p.channel != CH_CHAT)
        return;
    auto it = chat_seqs.find(p.seq);
    if (it == chat_seqs.end())
        return;
    string id = it->second;
    chat_seqs.erase(it);

    OutMessage& msg = outbox[id];
    msg.waiting--;
    if (!ok)
        msg.failed = true;
    if (msg.waiting > 0)
        return;

    if (msg.failed)
        emit(Event("error").str("text", "message " + id + " did not reach everyone"));
    else
        emit(Event("delivered").str("id", id));
    outbox.erase(id);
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

        // 3. file pieces that may go out now
        pump_files();

        // 4. timers: resends, dead peers, pings
        for (const Pending& p : rel.tick(now_ms()))
            mem.on_gave_up(p, now_ms());
        if (!quitting)
            mem.tick(now_ms());

        // 5. leaving: stop once our LEFT messages are ACKed, or after 1 second
        if (quitting && (rel.waiting() == 0 || now_ms() - quit_at > 1000))
            return;
    }
}