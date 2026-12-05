#pragma once
#include <cstdint>
#include <string>
#include <vector>
using namespace std;

// An IPv4 address and port, both in normal (host) byte order.
struct Address {
    uint32_t ip = 0;
    uint16_t port = 0;
};

// "127.0.0.1", 5001 -> Address. Throws if the IP is not a.b.c.d
Address make_address(const string& ip, uint16_t port);

// Address -> "127.0.0.1:5001"
string addr_text(const Address& a);

// A UDP socket bound to one port. Works on Windows and Linux.
class UdpSocket {
public:
    explicit UdpSocket(uint16_t port);   // port 0 = any free port
    ~UdpSocket();

    void send_to(const vector<uint8_t>& data, const Address& to);

    // Waits up to timeout_ms for one packet. Reads it straight into buf,
    // so the caller can keep reusing the same buffer. False if none came.
    bool receive(vector<uint8_t>& buf, Address& from, int timeout_ms);

    uint16_t port() const;

private:
    uintptr_t sock;
};