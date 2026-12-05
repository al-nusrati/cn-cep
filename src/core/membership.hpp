#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <random>
#include <string>
#include <vector>
#include "net/reliable.hpp"
using namespace std;

// control packet types (channel CH_CONTROL)
const uint8_t T_JOIN = 0x10;      // newcomer -> any member: "let me in"      payload: name
const uint8_t T_MEMBERS = 0x11;   // member -> newcomer: part of the list     payload: entries
const uint8_t T_HELLO = 0x12;     // newcomer -> every member: "I am here"    payload: name
const uint8_t T_PING = 0x13;      // every second, to one random member       payload: name
const uint8_t T_LEFT = 0x14;      // "this peer is gone"                      payload: id, reason

const int PING_EVERY_MS = 1000;

struct Member {
    uint32_t id = 0;
    Address addr;
    string name;
};

// member list <-> packets (split so each payload fits in one packet)
vector<vector<uint8_t>> members_to_payloads(const vector<Member>& list);
vector<Member> members_from_payload(const vector<uint8_t>& payload);

// Who is in the group. No server:
//  join:   send JOIN to any one member, get the list back, say HELLO to everyone
//  alive:  every second ping one random member; its ACK means it is alive
//  dead:   a packet that gets no ACK after MAX_TRIES -> that peer is gone, tell everyone
class Membership {
public:
    Membership(Reliable& rel, uint32_t my_id, const string& my_name);

    void join(const Address& contact, uint64_t now);
    void leave(uint64_t now);

    // give it every NEW packet on CH_CONTROL
    void on_control(const Header& h, const vector<uint8_t>& payload, const Address& from, uint64_t now);

    // give it every packet that Reliable gave up on
    void on_gave_up(const Pending& p, uint64_t now);

    void tick(uint64_t now);

    const map<uint32_t, Member>& members() const { return list; }

    // the engine sets these to report changes
    function<void(const Member&)> on_join = [](const Member&) {};
    function<void(const Member&, const string&)> on_left = [](const Member&, const string&) {};

private:
    Reliable& rel;
    uint32_t my_id;
    string my_name;
    map<uint32_t, Member> list;   // everyone except me
    uint64_t last_ping = 0;
    mt19937 rng;

    void add(uint32_t id, const Address& addr, const string& name);
    void remove(uint32_t id, const string& reason, bool tell_others, uint64_t now);
    vector<uint8_t> name_payload() const;
};