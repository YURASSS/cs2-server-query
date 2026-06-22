// csq-query: a small command-line tool that queries a Source/CS2 game server
// using the A2S protocol and prints server info, players, or rules.
//
// Usage:
//   csq-query <host:port> [info|players|rules|all]
//
// Examples:
//   csq-query 1.2.3.4:27015
//   csq-query 1.2.3.4:27015 players
//   csq-query cs.example.com:27015 all

#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string>

#include "csq/a2s.hpp"
#include "csq/udp_socket.hpp"

namespace {

int print_usage(const char* argv0) {
    std::cerr << "usage: " << argv0 << " <host:port> [info|players|rules|all]\n";
    return 2;
}

bool parse_endpoint(const std::string& s, std::string& host, uint16_t& port) {
    const auto colon = s.rfind(':');
    if (colon == std::string::npos || colon == 0 || colon + 1 >= s.size()) {
        return false;
    }
    host = s.substr(0, colon);
    try {
        const int p = std::stoi(s.substr(colon + 1));
        if (p < 1 || p > 65535) return false;
        port = static_cast<uint16_t>(p);
    } catch (...) {
        return false;
    }
    return true;
}

void print_info(csq::A2SClient& client) {
    const csq::ServerInfo si = client.info();
    std::cout << "Server info\n"
              << "  name        : " << si.name << "\n"
              << "  map         : " << si.map << "\n"
              << "  game        : " << si.game << " (" << si.folder << ")\n"
              << "  app id      : " << si.app_id << "\n"
              << "  players     : " << static_cast<int>(si.players) << "/"
              << static_cast<int>(si.max_players) << " (bots: "
              << static_cast<int>(si.bots) << ")\n"
              << "  type/os     : " << si.server_type << "/" << si.environment
              << "\n"
              << "  vac         : " << (si.vac_secured ? "secured" : "off")
              << "\n";
    if (si.has_keywords) std::cout << "  keywords    : " << si.keywords << "\n";
}

void print_players(csq::A2SClient& client) {
    const auto players = client.players();
    std::cout << "Players (" << players.size() << ")\n";
    for (const auto& p : players) {
        std::cout << "  " << std::setw(3) << static_cast<int>(p.index) << "  "
                  << std::setw(6) << p.score << "  " << std::fixed
                  << std::setprecision(0) << p.duration_seconds << "s  "
                  << p.name << "\n";
    }
}

void print_rules(csq::A2SClient& client) {
    const auto rules = client.rules();
    std::cout << "Rules (" << rules.size() << ")\n";
    for (const auto& [key, value] : rules) {
        std::cout << "  " << key << " = " << value << "\n";
    }
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return print_usage(argv[0]);

    std::string host;
    uint16_t port = 0;
    if (!parse_endpoint(argv[1], host, port)) {
        std::cerr << "error: invalid endpoint '" << argv[1] << "'\n";
        return print_usage(argv[0]);
    }

    const std::string what = (argc >= 3) ? argv[2] : "info";

    try {
        csq::A2SClient client(host, port, std::chrono::milliseconds(2000));
        if (what == "info") {
            print_info(client);
        } else if (what == "players") {
            print_players(client);
        } else if (what == "rules") {
            print_rules(client);
        } else if (what == "all") {
            print_info(client);
            std::cout << "\n";
            print_players(client);
            std::cout << "\n";
            print_rules(client);
        } else {
            return print_usage(argv[0]);
        }
    } catch (const csq::TimeoutError&) {
        std::cerr << "error: timed out (server offline or blocking queries?)\n";
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
