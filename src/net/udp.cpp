// System socket headers come FIRST, before any file with "using namespace std".
// Otherwise Windows' own "byte" type clashes with std::byte.
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
typedef int socklen_t;
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#define closesocket close
#endif

#include <cstdio>
#include <stdexcept>
#include "net/udp.hpp"

const size_t RECV_SIZE = 2048;   // bigger than MAX_PACKET (1400)

// Windows needs WSAStartup once before any socket call
static void start_sockets() {
#ifdef _WIN32
    static bool started = false;
    if (!started) {
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
            throw runtime_error("WSAStartup failed");
        started = true;
    }
#endif
}

static sockaddr_in to_sockaddr(const Address& a) {
    sockaddr_in s = {};
    s.sin_family = AF_INET;
    s.sin_addr.s_addr = htonl(a.ip);
    s.sin_port = htons(a.port);
    return s;
}

Address make_address(const string& ip, uint16_t port) {
    unsigned b1, b2, b3, b4;
    char extra;
    if (sscanf(ip.c_str(), "%u.%u.%u.%u%c", &b1, &b2, &b3, &b4, &extra) != 4 ||
        b1 > 255 || b2 > 255 || b3 > 255 || b4 > 255)
        throw runtime_error("bad IP: " + ip);
    Address a;
    a.ip = (b1 << 24) | (b2 << 16) | (b3 << 8) | b4;
    a.port = port;
    return a;
}

string addr_text(const Address& a) {
    return to_string(a.ip >> 24) + "." + to_string((a.ip >> 16) & 0xFF) + "." +
           to_string((a.ip >> 8) & 0xFF) + "." + to_string(a.ip & 0xFF) + ":" + to_string(a.port);
}

UdpSocket::UdpSocket(uint16_t port) {
    start_sockets();
    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock == (uintptr_t)-1)
        throw runtime_error("socket() failed");

    // bind to 0.0.0.0, so other laptops on the network can reach us too
    sockaddr_in me = {};
    me.sin_family = AF_INET;
    me.sin_addr.s_addr = htonl(INADDR_ANY);
    me.sin_port = htons(port);
    if (bind(sock, (sockaddr*)&me, sizeof(me)) != 0) {
        closesocket(sock);
        throw runtime_error("bind() failed, is port " + to_string(port) + " already used?");
    }
}

UdpSocket::~UdpSocket() {
    closesocket(sock);
}

void UdpSocket::send_to(const vector<uint8_t>& data, const Address& to) {
    sockaddr_in s = to_sockaddr(to);
    sendto(sock, (const char*)data.data(), (int)data.size(), 0, (sockaddr*)&s, sizeof(s));
}

bool UdpSocket::receive(vector<uint8_t>& buf, Address& from, int timeout_ms) {
    fd_set ready;
    FD_ZERO(&ready);
    FD_SET(sock, &ready);
    timeval tv;
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;

    if (select((int)sock + 1, &ready, nullptr, nullptr, &tv) <= 0)
        return false;   // timeout

    buf.resize(RECV_SIZE);   // same buffer every time; only grows the first time
    sockaddr_in s = {};
    socklen_t len = sizeof(s);
    int n = recvfrom(sock, (char*)buf.data(), (int)buf.size(), 0, (sockaddr*)&s, &len);
    if (n < 0)
        return false;   // e.g. Windows reports "port unreachable" this way

    buf.resize(n);
    from.ip = ntohl(s.sin_addr.s_addr);
    from.port = ntohs(s.sin_port);
    return true;
}

uint16_t UdpSocket::port() const {
    sockaddr_in s = {};
    socklen_t len = sizeof(s);
    getsockname(sock, (sockaddr*)&s, &len);
    return ntohs(s.sin_port);
}