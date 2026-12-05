#include <iostream>
#include <random>
#include <string>
#include "net/udp.hpp"
#include "protocol/packet.hpp"
using namespace std;

// Step 5 demo:
//   terminal 1:  peer --name a --port 5001
//   terminal 2:  peer --name b --port 5002 --to 127.0.0.1:5001
// b sends one hello packet to a, a answers with an ACK.
// Logs go to stderr; stdout is kept for the app (step 8).

int main(int argc, char* argv[]) {
    string name = "peer";
    int port = 5000;
    string to;

    for (int i = 1; i + 1 < argc; i += 2) {
        string key = argv[i];
        if (key == "--name") name = argv[i + 1];
        else if (key == "--port") port = stoi(argv[i + 1]);
        else if (key == "--to") to = argv[i + 1];
    }

    random_device rd;
    uint32_t my_id = rd();

    try {
        UdpSocket sock(port);
        cerr << name << " (" << hex << my_id << dec << ") listening on port " << sock.port() << endl;

        vector<uint8_t> buf;   // the one receive buffer, reused for every packet
        Address from;
        Header h;
        vector<uint8_t> payload;

        if (!to.empty()) {
            size_t colon = to.find(':');
            Address dest = make_address(to.substr(0, colon), stoi(to.substr(colon + 1)));

            Header hello;
            hello.channel = CH_CHAT;
            hello.sender = my_id;
            hello.seq = 1;
            string text = "hello from " + name;
            sock.send_to(pack(hello, vector<uint8_t>(text.begin(), text.end())), dest);
            cerr << "sent seq=1 to " << addr_text(dest) << endl;

            if (sock.receive(buf, from, 1000) && unpack(buf, h, payload))
                cerr << "got ack=" << h.ack << " from " << addr_text(from) << endl;
            else
                cerr << "no answer within 1 second" << endl;
            return 0;
        }

        while (true) {
            if (!sock.receive(buf, from, 1000))
                continue;
            if (!unpack(buf, h, payload)) {
                cerr << "dropped a bad packet from " << addr_text(from) << endl;
                continue;
            }
            cerr << "got seq=" << h.seq << " from " << addr_text(from) << ": "
                 << string(payload.begin(), payload.end()) << endl;

            Header ack;
            ack.channel = h.channel;
            ack.sender = my_id;
            ack.ack = h.seq;
            sock.send_to(pack(ack, {}), from);
        }
    } catch (const exception& e) {
        cerr << "error: " << e.what() << endl;
        return 1;
    }
}