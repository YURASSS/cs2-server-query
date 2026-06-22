#include "csq/udp_socket.hpp"

#include <cstring>
#include <stdexcept>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
using socket_t = SOCKET;
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
using socket_t = int;
constexpr socket_t INVALID_SOCKET = -1;
#endif

namespace csq {

namespace {

#ifdef _WIN32
// RAII guard so WSAStartup/WSACleanup are balanced for the process lifetime.
struct WinsockInit {
    WinsockInit() {
        WSADATA d;
        if (WSAStartup(MAKEWORD(2, 2), &d) != 0) {
            throw SocketError("WSAStartup failed");
        }
    }
    ~WinsockInit() { WSACleanup(); }
};
const WinsockInit g_winsock_init;
#endif

void close_socket(socket_t s) {
    if (s == INVALID_SOCKET) return;
#ifdef _WIN32
    closesocket(s);
#else
    ::close(s);
#endif
}

}  // namespace

UdpSocket::UdpSocket(const std::string& host, uint16_t port,
                     std::chrono::milliseconds timeout)
    : timeout_(timeout) {
    addrinfo hints{};
    hints.ai_family = AF_INET;  // A2S endpoints are IPv4 in practice.
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_protocol = IPPROTO_UDP;

    addrinfo* result = nullptr;
    const std::string port_str = std::to_string(port);
    if (getaddrinfo(host.c_str(), port_str.c_str(), &hints, &result) != 0 ||
        result == nullptr) {
        throw SocketError("could not resolve host: " + host);
    }

    socket_t s = socket(result->ai_family, result->ai_socktype,
                        result->ai_protocol);
    if (s == INVALID_SOCKET) {
        freeaddrinfo(result);
        throw SocketError("socket() failed");
    }

    if (connect(s, result->ai_addr, static_cast<int>(result->ai_addrlen)) != 0) {
        close_socket(s);
        freeaddrinfo(result);
        throw SocketError("connect() failed for " + host);
    }
    freeaddrinfo(result);

    fd_ = static_cast<decltype(fd_)>(s);
}

UdpSocket::~UdpSocket() { close_socket(static_cast<socket_t>(fd_)); }

void UdpSocket::send(const std::vector<uint8_t>& payload) {
    const auto s = static_cast<socket_t>(fd_);
    const auto n =
        ::send(s, reinterpret_cast<const char*>(payload.data()),
               static_cast<int>(payload.size()), 0);
    if (n < 0) throw SocketError("send() failed");
}

std::vector<uint8_t> UdpSocket::recv() {
    const auto s = static_cast<socket_t>(fd_);

    fd_set set;
    FD_ZERO(&set);
    FD_SET(s, &set);

    timeval tv{};
    tv.tv_sec = static_cast<long>(timeout_.count() / 1000);
    tv.tv_usec = static_cast<long>((timeout_.count() % 1000) * 1000);

    const int ready =
        select(static_cast<int>(s) + 1, &set, nullptr, nullptr, &tv);
    if (ready == 0) throw TimeoutError();
    if (ready < 0) throw SocketError("select() failed");

    std::vector<uint8_t> buf(65535);
    const auto n = ::recv(s, reinterpret_cast<char*>(buf.data()),
                          static_cast<int>(buf.size()), 0);
    if (n < 0) throw SocketError("recv() failed");
    buf.resize(static_cast<std::size_t>(n));
    return buf;
}

}  // namespace csq
