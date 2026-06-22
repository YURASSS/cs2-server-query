#pragma once

#include <chrono>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace csq {

// Minimal, cross-platform (Winsock / POSIX) connected UDP socket with a
// receive timeout. Intentionally tiny: A2S only needs "send a datagram,
// wait up to T ms for a reply".
class UdpSocket {
public:
    UdpSocket(const std::string& host, uint16_t port,
              std::chrono::milliseconds timeout);
    ~UdpSocket();

    UdpSocket(const UdpSocket&) = delete;
    UdpSocket& operator=(const UdpSocket&) = delete;

    void send(const std::vector<uint8_t>& payload);

    // Blocks until a datagram arrives or the timeout elapses.
    // Throws TimeoutError on timeout, SocketError on failure.
    std::vector<uint8_t> recv();

private:
#ifdef _WIN32
    unsigned long long fd_;  // SOCKET
#else
    int fd_ = -1;
#endif
    std::chrono::milliseconds timeout_;
};

class SocketError : public std::runtime_error {
public:
    explicit SocketError(const std::string& what) : std::runtime_error(what) {}
};

class TimeoutError : public std::runtime_error {
public:
    TimeoutError() : std::runtime_error("socket receive timed out") {}
};

}  // namespace csq
