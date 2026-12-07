#include "core/engine.hpp"
#include <fstream>
#include <iostream>
#include <random>
#include <set>
#include <thread>
#include "storage/chunker.hpp"
#include "storage/hash.hpp"
#include "storage/placement.hpp"
#include "picosha2.h"

static uint32_t random_id() {
    random_device rd;
    return rd();
}

Engine::Engine(const string& name, uint16_t port)
    : name(name), my_id(random_id()), sock(port), rel(sock, my_id), mem(rel, my_id, name) {
    mem.on_join = [this](const Member& m) {
        emit(Event("peer_joined").str("id", hex8(m.id)).str("name", m.name));
        // tell a newcomer about the files we shared
        for (auto& [file_id, f] : files)
            if (f.owner == my_id)
                send_blob(m, KIND_FILE, file_info_to_bytes(f));
    };
    mem.on_left = [this](const Member& m, const string& why) {
        emit(Event("peer_left").str("id", hex8(m.id)).str("reason", why));
        // stop sending file pieces to it, and forget its half-sent blobs
        deque<OutBlob> keep;
        for (OutBlob& o : file_queue)
            if (o.peer != m.id)
                keep.push_back(o);
        file_queue.swap(keep);
        assembler.drop_sender(m.id);
        // chunks we were getting from it: ask the next source
        for (auto& [file_id, d] : downloads) {
            vector<size_t> lost;
            for (auto& [chunk, ask] : d.asking)
                if (ask.first == m.id)
                    lost.push_back(chunk);
            for (size_t chunk : lost)
                source_failed(d, file_id, chunk, m.id, true);
        }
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
        start_download(c["file_id"], c["save_to"]);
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
    } else if (h.channel == CH_FILE && h.type == T_GET) {
        // someone wants a chunk: send it if we keep it, else say so
        string hash(payload.begin(), payload.end());
        Member asker;
        asker.id = h.sender;
        asker.addr = from;
        if (store.count(hash))
            send_chunk(asker, KIND_CHUNK, hash);
        else
            rel.send(from, CH_FILE, T_MISSING, payload, now_ms());
    } else if (h.channel == CH_FILE && h.type == T_MISSING) {
        // that peer does not have the chunk (yet): ask the next source, no alarm
        string hash(payload.begin(), payload.end());
        for (auto& [file_id, d] : downloads) {
            vector<size_t> lost;
            for (auto& [chunk, ask] : d.asking)
                if (ask.first == h.sender && d.info.m.chunk_hashes[chunk] == hash)
                    lost.push_back(chunk);
            for (size_t chunk : lost)
                source_failed(d, file_id, chunk, h.sender, false);
        }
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
    ifstream probe(path, ios::binary | ios::ate);
    if (probe && (uint64_t)probe.tellg() > MAX_SHARE) {
        emit(Event("error").str("text", "cannot share: files up to 200 MB only"));
        return;
    }

    // read the file once; build the manifest from its chunks
    // (no second whole-file copy in memory, so a big file does not double the memory)
    vector<vector<uint8_t>> chunks;
    try {
        chunks = split_file(path);
    } catch (const exception& e) {
        emit(Event("error").str("text", string("cannot share: ") + e.what()));
        return;
    }
    FileInfo f;
    size_t cut = path.find_last_of("/\\");
    f.m.name = (cut == string::npos) ? path : path.substr(cut + 1);
    picosha2::hash256_one_by_one whole;
    for (auto& chunk : chunks) {
        f.m.size += chunk.size();
        f.m.chunk_hashes.push_back(sha256_hex(chunk));
        whole.process(chunk.begin(), chunk.end());
    }
    whole.finish();
    f.m.file_hash = picosha2::get_hash_hex_string(whole);
    f.owner = my_id;

    vector<uint32_t> others;
    for (auto& [id, m] : mem.members())
        others.push_back(id);

    for (size_t i = 0; i < chunks.size(); i++) {
        const string& hash = f.m.chunk_hashes[i];
        store[hash] = move(chunks[i]);   // move, not copy: the store keeps the only copy
        vector<uint32_t> holders = pick_holders(hash, others, 2);
        f.holders.push_back(holders);
        for (uint32_t id : holders)
            send_chunk(mem.members().at(id), KIND_STORE, hash);
    }

    // the announcement goes after the chunks, so the copies are in place first
    files[f.m.file_hash] = f;
    vector<uint8_t> info = file_info_to_bytes(f);
    for (auto& [id, m] : mem.members())
        send_blob(m, KIND_FILE, info);

    cerr << "sharing " << f.m.name << ": " << chunks.size() << " chunks, "
         << file_queue.size() << " blobs queued" << endl;
    emit_file_added(f);
}

// small data (a file announcement): the bytes travel in the queue
void Engine::send_blob(const Member& to, uint8_t kind, const vector<uint8_t>& data) {
    OutBlob o;
    o.peer = to.id;
    o.to = to.addr;
    o.kind = kind;
    o.blob = next_blob++;
    o.data = data;
    file_queue.push_back(o);
}

// a chunk we keep: only its hash travels in the queue
void Engine::send_chunk(const Member& to, uint8_t kind, const string& hash) {
    OutBlob o;
    o.peer = to.id;
    o.to = to.addr;
    o.kind = kind;
    o.blob = next_blob++;
    o.chunk_hash = hash;
    file_queue.push_back(o);
}

// keep at most FILE_WINDOW file pieces waiting for ACKs; send more as ACKs come back
void Engine::pump_files() {
    while (!file_queue.empty() && rel.waiting_on(CH_FILE) < FILE_WINDOW) {
        OutBlob& o = file_queue.front();
        if (!o.chunk_hash.empty() && !store.count(o.chunk_hash)) {
            file_queue.pop_front();   // cannot happen: we only queue chunks we keep
            continue;
        }
        const vector<uint8_t>& data = o.chunk_hash.empty() ? o.data : store[o.chunk_hash];
        rel.send(o.to, CH_FILE, T_PIECE, make_piece(o.kind, o.blob, data, o.offset), now_ms());
        o.offset += PIECE_DATA;
        if (o.offset >= data.size())   // that was the last piece (an empty blob has one piece)
            file_queue.pop_front();
    }
}

void Engine::handle_blob(uint8_t kind, const vector<uint8_t>& data, uint32_t sender) {
    if (kind == KIND_STORE) {
        string hash = sha256_hex(data);
        store[hash] = data;
        cerr << "keeping chunk " << hash.substr(0, 8) << " (" << data.size() << " bytes) for "
             << hex8(sender) << ", " << store.size() << " chunks kept" << endl;
    } else if (kind == KIND_CHUNK) {
        got_chunk(data, sender);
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

// ---- downloads ----
// Every chunk has a list of sources: its 2 holders, then the owner.
// We ask up to ASK_AT_ONCE chunks at a time, from different peers when we can.
// A source that leaves, times out or does not have the chunk -> try the next one.

void Engine::start_download(const string& file_id, const string& save_to) {
    auto it = files.find(file_id);
    if (it == files.end()) {
        emit(Event("error").str("text", "unknown file " + file_id));
        return;
    }
    if (save_to.empty() || downloads.count(file_id)) {
        emit(Event("error").str("text", "download needs save_to, and only one download per file"));
        return;
    }

    Download d;
    d.save_to = save_to;
    d.info = it->second;
    size_t n = d.info.m.chunk_hashes.size();
    d.data.resize(n);
    d.have.assign(n, false);
    d.next.assign(n, 0);
    for (size_t i = 0; i < n; i++) {
        d.sources.push_back(d.info.holders[i]);
        d.sources[i].push_back(d.info.owner);
    }
    downloads[file_id] = d;
    cerr << "downloading " << d.info.m.name << ": " << n << " chunks" << endl;
    if (n == 0)
        finish_download(file_id);
}

// this source will not give us the chunk: forget the request, the next tick asks someone else
void Engine::source_failed(Download& d, const string& file_id, size_t chunk, uint32_t peer, bool report) {
    d.asking.erase(chunk);
    if (report)
        emit(Event("source_failed").str("file_id", file_id).str("peer", hex8(peer)));
    else
        cerr << "chunk " << chunk << " not at " << hex8(peer) << " yet, asking the next source" << endl;
}

void Engine::tick_downloads() {
    uint64_t now = now_ms();
    vector<string> finished, failed;

    for (auto& [file_id, d] : downloads) {
        // a source that stayed quiet for too long
        vector<size_t> slow;
        for (auto& [chunk, ask] : d.asking)
            if (now - ask.second > CHUNK_TIMEOUT_MS)
                slow.push_back(chunk);
        for (size_t chunk : slow)
            source_failed(d, file_id, chunk, d.asking[chunk].first, true);

        // ask for more chunks, up to ASK_AT_ONCE at a time
        for (size_t i = 0; i < d.have.size() && d.asking.size() < ASK_AT_ONCE; i++) {
            if (d.have[i] || d.asking.count(i))
                continue;
            const string& hash = d.info.m.chunk_hashes[i];

            // we keep it already (we are a holder or the owner)
            auto mine = store.find(hash);
            if (mine != store.end()) {
                d.data[i] = mine->second;
                d.have[i] = true;
                d.done++;
                continue;
            }

            // next source that is still in the group
            uint32_t peer = 0;
            while (d.next[i] < d.sources[i].size()) {
                uint32_t p = d.sources[i][d.next[i]++];
                if (mem.members().count(p)) {
                    peer = p;
                    break;
                }
            }
            if (peer == 0) {
                emit(Event("error").str("text", "download of " + d.info.m.name +
                                                " failed: no peer has chunk " + to_string(i)));
                failed.push_back(file_id);
                break;
            }
            rel.send(mem.members().at(peer).addr, CH_FILE, T_GET,
                     vector<uint8_t>(hash.begin(), hash.end()), now);
            d.asking[i] = {peer, now};
        }
        if (d.done == d.have.size())
            finished.push_back(file_id);
    }

    for (const string& id : failed)
        downloads.erase(id);
    for (const string& id : finished)
        finish_download(id);
}

// a chunk arrived: check its SHA-256 against every chunk we wait for
void Engine::got_chunk(const vector<uint8_t>& data, uint32_t sender) {
    string hash = sha256_hex(data);
    for (auto& [file_id, d] : downloads) {
        bool used = false;
        for (size_t i = 0; i < d.have.size(); i++) {
            if (d.have[i] || d.info.m.chunk_hashes[i] != hash)
                continue;
            d.data[i] = data;
            d.have[i] = true;
            d.done++;
            d.asking.erase(i);
            used = true;
        }
        if (!used)
            continue;

        // sources = how many different peers are sending to us right now
        set<uint32_t> peers = {sender};
        for (auto& [chunk, ask] : d.asking)
            peers.insert(ask.first);
        emit(Event("progress").str("file_id", file_id).num("done", d.done)
                 .num("total", d.have.size()).num("sources", peers.size()));
    }
}

// all chunks are here: check the whole-file SHA-256, then write the file
void Engine::finish_download(const string& file_id) {
    Download& d = downloads[file_id];

    // hash the chunks one after another, without gluing them into one big copy
    picosha2::hash256_one_by_one hasher;
    for (auto& chunk : d.data)
        hasher.process(chunk.begin(), chunk.end());
    hasher.finish();
    bool verified = picosha2::get_hash_hex_string(hasher) == d.info.m.file_hash;

    try {
        join_chunks(d.data, d.save_to);
        emit(Event("download_done").str("file_id", file_id).str("path", d.save_to).flag("verified", verified));
        cerr << "saved " << d.save_to << (verified ? " (SHA-256 OK)" : " (SHA-256 MISMATCH)") << endl;
    } catch (const exception& e) {
        emit(Event("error").str("text", string("cannot save: ") + e.what()));
    }
    downloads.erase(file_id);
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

        // 3. downloads ask for chunks, file pieces go out
        tick_downloads();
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