#include "core/membership.hpp"
#include <iostream>
#include "common/bytes.hpp"

// ---- small helpers for strings inside payloads ----

static void put_text(ByteWriter& w, const string& s) {
    w.put_u8(s.size());
    for (char c : s)
        w.put_u8(c);
}

static string get_text(ByteReader& r) {
    uint8_t n = r.get_u8();
    string s;
    for (int i = 0; i < n; i++)
        s += (char)r.get_u8();
    return s;
}

// one entry: id(4) ip(4) port(2) name_len(1) name
vector<vector<uint8_t>> members_to_payloads(const vector<Member>& list) {
    const size_t room = MAX_PACKET - HEADER_SIZE;
    vector<vector<uint8_t>> out;
    ByteWriter w;
    for (const Member& m : list) {
        size_t entry = 11 + m.name.size();
        if (w.buf.size() + entry > room) {
            out.push_back(w.buf);
            w.buf.clear();
        }
        w.put_u32(m.id);
        w.put_u32(m.addr.ip);
        w.put_u16(m.addr.port);
        put_text(w, m.name);
    }
    if (!w.buf.empty() || out.empty())
        out.push_back(w.buf);
    return out;
}

vector<Member> members_from_payload(const vector<uint8_t>& payload) {
    ByteReader r(payload);
    vector<Member> list;
    while (r.left() > 0) {
        Member m;
        m.id = r.get_u32();
        m.addr.ip = r.get_u32();
        m.addr.port = r.get_u16();
        m.name = get_text(r);
        list.push_back(m);
    }
    return list;
}

// ---- Membership ----

Membership::Membership(Reliable& rel, uint32_t my_id, const string& my_name)
    : rel(rel), my_id(my_id), my_name(my_name.substr(0, 32)), rng(my_id) {}

vector<uint8_t> Membership::name_payload() const {
    ByteWriter w;
    put_text(w, my_name);
    return w.buf;
}

void Membership::add(uint32_t id, const Address& addr, const string& name) {
    if (id == my_id || list.count(id))
        return;
    Member m;
    m.id = id;
    m.addr = addr;
    m.name = name;
    list[id] = m;
    on_join(m);
}

void Membership::remove(uint32_t id, const string& reason, bool tell_others, uint64_t now) {
    auto it = list.find(id);
    if (it == list.end())
        return;
    Member gone = it->second;
    list.erase(it);
    rel.forget(gone.addr);   // stop resending to a peer that is gone
    on_left(gone, reason);

    if (tell_others) {
        ByteWriter w;
        w.put_u32(id);
        put_text(w, reason);
        for (auto& [other_id, m] : list)
            rel.send(m.addr, CH_CONTROL, T_LEFT, w.buf, now);
    }
}

void Membership::join(const Address& contact, uint64_t now) {
    rel.send(contact, CH_CONTROL, T_JOIN, name_payload(), now);
}

void Membership::leave(uint64_t now) {
    ByteWriter w;
    w.put_u32(my_id);
    put_text(w, "quit");
    for (auto& [id, m] : list)
        rel.send(m.addr, CH_CONTROL, T_LEFT, w.buf, now);
}

void Membership::on_control(const Header& h, const vector<uint8_t>& payload, const Address& from, uint64_t now) {
    try {
        if (h.type == T_JOIN) {
            // send the newcomer everyone we know, plus ourselves (ip 0 = "use the address you got this from")
            vector<Member> all;
            Member me;
            me.id = my_id;
            me.name = my_name;
            all.push_back(me);
            for (auto& [id, m] : list)
                all.push_back(m);
            for (const auto& part : members_to_payloads(all))
                rel.send(from, CH_CONTROL, T_MEMBERS, part, now);

            ByteReader r(payload);
            add(h.sender, from, get_text(r));
        } else if (h.type == T_MEMBERS) {
            for (Member m : members_from_payload(payload)) {
                if (m.addr.ip == 0)
                    m.addr = from;
                // a 127.x.x.x address only works on the sender's own computer
                if ((m.addr.ip >> 24) == 127 && (from.ip >> 24) != 127)
                    m.addr.ip = from.ip;
                if (m.id == my_id || list.count(m.id))
                    continue;
                add(m.id, m.addr, m.name);
                if (m.id != h.sender)
                    rel.send(m.addr, CH_CONTROL, T_HELLO, name_payload(), now);
            }
        } else if (h.type == T_HELLO || h.type == T_PING) {
            // a ping from someone we had dropped puts them back in the list
            ByteReader r(payload);
            add(h.sender, from, get_text(r));
        } else if (h.type == T_LEFT) {
            ByteReader r(payload);
            uint32_t id = r.get_u32();
            string reason = get_text(r);
            remove(id, reason, false, now);
        }
    } catch (const exception&) {
        cerr << "bad control packet from " << addr_text(from) << endl;
    }
}

void Membership::on_gave_up(const Pending& p, uint64_t now) {
    for (auto& [id, m] : list) {
        if (m.addr.ip == p.to.ip && m.addr.port == p.to.port) {
            remove(id, "no answer", true, now);
            return;
        }
    }
}

void Membership::tick(uint64_t now) {
    if (list.empty() || now - last_ping < (uint64_t)PING_EVERY_MS)
        return;
    last_ping = now;

    // ping one random member; Reliable resends it, and gives up if it never answers
    auto it = list.begin();
    advance(it, uniform_int_distribution<size_t>(0, list.size() - 1)(rng));
    rel.send(it->second.addr, CH_CONTROL, T_PING, name_payload(), now);
}