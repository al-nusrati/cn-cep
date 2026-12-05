#include <iostream>
#include <random>
#include <string>
#include "core/membership.hpp"
#include "net/reliable.hpp"
#include "net/udp.hpp"
#include "protocol/packet.hpp"
using namespace std;

// Step 7 demo: peers find each other and notice when one is gone.
//   terminal 1:  peer --name a --port 5001
//   terminal 2:  peer --name b --port 5002 --join 127.0.0.1:5001
//   terminal 3:  peer --name c --port 5003 --join 127.0.0.1:5001
// Close one terminal (Ctrl+C) and the others print "left ... no answer".
// Logs go to stderr; stdout is kept for the app (step 8).

void print_members(const Membership& mem) {
    cerr << "members now:";
    for (auto& [id, m] : mem.members())
        cerr << " " << m.name;
    cerr << endl;
}

int main(int argc, char* argv[]) {
    string name = "peer";
    int port = 5000;
    string join;

    for (int i = 1; i + 1 < argc; i += 2) {
        string key = argv[i];
        if (key == "--name") name = argv[i + 1];
        else if (key == "--port") port = stoi(argv[i + 1]);
        else if (key == "--join") join = argv[i + 1];
    }

    random_device rd;
    uint32_t my_id = rd();

    try {
        UdpSocket sock(port);
        Reliable rel(sock, my_id);
        Membership mem(rel, my_id, name);
        cerr << name << " (" << hex << my_id << dec << ") listening on port " << sock.port() << endl;

        mem.on_join = [&](const Member& m) {
            cerr << "joined: " << m.name << " at " << addr_text(m.addr) << endl;
            print_members(mem);
        };
        mem.on_left = [&](const Member& m, const string& why) {
            cerr << "left: " << m.name << " (" << why << ")" << endl;
            print_members(mem);
        };

        if (!join.empty()) {
            size_t colon = join.find(':');
            mem.join(make_address(join.substr(0, colon), stoi(join.substr(colon + 1))), now_ms());
        }

        vector<uint8_t> buf;   // the one receive buffer, reused for every packet
        Address from;
        Header h;
        vector<uint8_t> payload;

        while (true) {
            if (sock.receive(buf, from, 50) && unpack(buf, h, payload) && rel.on_packet(h, from)) {
                if (h.channel == CH_CONTROL)
                    mem.on_control(h, payload, from, now_ms());
            }
            for (const Pending& p : rel.tick(now_ms()))
                mem.on_gave_up(p, now_ms());
            mem.tick(now_ms());
        }
    } catch (const exception& e) {
        cerr << "error: " << e.what() << endl;
        return 1;
    }
}