#include <iostream>
#include <random>
#include <string>
#include "net/reliable.hpp"
#include "net/udp.hpp"
#include "protocol/packet.hpp"
using namespace std;

// Step 6 demo: reliable delivery with timeouts.
//   terminal 1:  peer --name a --port 5001 --drop 0.3
//   terminal 2:  peer --name b --port 5002 --to 127.0.0.1:5001 --count 10 --drop 0.3
// --drop throws away that share of arriving packets on purpose, to fake a bad network.
// b sends 10 messages; lost ones are found by timeout and sent again.
// Logs go to stderr; stdout is kept for the app (step 8).

const uint8_t T_TEXT = 0x02;

int main(int argc, char* argv[]) {
    string name = "peer";
    int port = 5000;
    string to;
    int count = 5;
    double drop = 0;

    for (int i = 1; i + 1 < argc; i += 2) {
        string key = argv[i];
        if (key == "--name") name = argv[i + 1];
        else if (key == "--port") port = stoi(argv[i + 1]);
        else if (key == "--to") to = argv[i + 1];
        else if (key == "--count") count = stoi(argv[i + 1]);
        else if (key == "--drop") drop = stod(argv[i + 1]);
    }

    random_device rd;
    mt19937 rng(rd());
    uniform_real_distribution<double> chance(0, 1);
    uint32_t my_id = rd();

    try {
        UdpSocket sock(port);
        Reliable rel(sock, my_id);
        cerr << name << " (" << hex << my_id << dec << ") listening on port " << sock.port() << endl;

        vector<uint8_t> buf;   // the one receive buffer, reused for every packet
        Address from;
        Header h;
        vector<uint8_t> payload;

        bool sender = !to.empty();
        if (sender) {
            size_t colon = to.find(':');
            Address dest = make_address(to.substr(0, colon), stoi(to.substr(colon + 1)));
            for (int i = 1; i <= count; i++) {
                string text = name + " says " + to_string(i);
                rel.send(dest, CH_CHAT, T_TEXT, vector<uint8_t>(text.begin(), text.end()), now_ms());
            }
            cerr << "sent " << count << " messages to " << addr_text(dest) << endl;
        }

        while (true) {
            if (sock.receive(buf, from, 50)) {
                if (chance(rng) < drop)
                    cerr << "(dropped one packet on purpose)" << endl;
                else if (!unpack(buf, h, payload))
                    cerr << "bad packet from " << addr_text(from) << endl;
                else if (rel.on_packet(h, from))
                    cerr << "got seq=" << h.seq << ": " << string(payload.begin(), payload.end()) << endl;
            }

            for (const Pending& p : rel.tick(now_ms()))
                cerr << "gave up on seq=" << p.seq << " to " << addr_text(p.to) << endl;

            if (sender && rel.waiting() == 0) {
                cerr << "done: nothing left waiting for an ACK" << endl;
                return 0;
            }
        }
    } catch (const exception& e) {
        cerr << "error: " << e.what() << endl;
        return 1;
    }
}