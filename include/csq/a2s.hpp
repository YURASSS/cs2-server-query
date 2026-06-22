#pragma once

#include <chrono>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace csq {

// Parsed result of an A2S_INFO query (the "Source" response, header 'I').
// See https://developer.valvesoftware.com/wiki/Server_queries
struct ServerInfo {
    uint8_t protocol = 0;
    std::string name;      // hostname
    std::string map;       // current map
    std::string folder;    // game directory, e.g. "csgo"
    std::string game;      // human-readable game/mode name
    uint16_t app_id = 0;   // Steam App ID (730 = CS2)
    uint8_t players = 0;
    uint8_t max_players = 0;
    uint8_t bots = 0;
    char server_type = '?';   // 'd' dedicated, 'l' listen, 'p' SourceTV
    char environment = '?';   // 'l' linux, 'w' windows, 'm'/'o' mac
    bool visibility_private = false;
    bool vac_secured = false;

    // Extra Data Flag (EDF) fields. Presence depends on the server.
    bool has_port = false;
    uint16_t port = 0;
    bool has_steam_id = false;
    uint64_t steam_id = 0;
    bool has_keywords = false;
    std::string keywords;  // sv_tags
    bool has_game_id = false;
    uint64_t game_id = 0;
};

struct PlayerEntry {
    uint8_t index = 0;
    std::string name;
    int32_t score = 0;
    float duration_seconds = 0.0f;  // time connected
};

// A2S query client for a single server endpoint.
//
// Each query transparently performs the challenge/response handshake that
// modern Source servers require (an initial request is answered with a 4-byte
// challenge number which must be echoed back), and reassembles multi-part
// "split" responses.
class A2SClient {
public:
    A2SClient(std::string host, uint16_t port,
              std::chrono::milliseconds timeout = std::chrono::milliseconds(2000));

    ServerInfo info();
    std::vector<PlayerEntry> players();
    std::map<std::string, std::string> rules();

private:
    std::string host_;
    uint16_t port_;
    std::chrono::milliseconds timeout_;
};

}  // namespace csq
