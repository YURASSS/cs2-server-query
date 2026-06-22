#include "csq/a2s.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <vector>

#include "csq/byte_reader.hpp"
#include "csq/udp_socket.hpp"

namespace csq {

namespace {

constexpr int32_t kSinglePacket = -1;  // 0xFFFFFFFF
constexpr int32_t kSplitPacket = -2;   // 0xFFFFFFFE

constexpr uint8_t kRequestInfo = 0x54;
constexpr uint8_t kRequestPlayer = 0x55;
constexpr uint8_t kRequestRules = 0x56;

constexpr uint8_t kResponseChallenge = 0x41;  // 'A'
constexpr uint8_t kResponseInfo = 0x49;       // 'I'
constexpr uint8_t kResponsePlayer = 0x44;     // 'D'
constexpr uint8_t kResponseRules = 0x45;      // 'E'

void append_u32(std::vector<uint8_t>& out, uint32_t v) {
    out.push_back(static_cast<uint8_t>(v & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
}

// Receives a full application payload, transparently reassembling Source
// "split" responses. The returned buffer starts at the response type byte
// (the leading 0xFFFFFFFF/0xFFFFFFFE framing is stripped).
std::vector<uint8_t> receive_payload(UdpSocket& sock) {
    std::vector<uint8_t> first = sock.recv();
    ByteReader header_reader(first);
    const int32_t header = header_reader.read_i32();

    if (header == kSinglePacket) {
        return std::vector<uint8_t>(first.begin() + 4, first.end());
    }
    if (header != kSplitPacket) {
        throw ParseError("unknown response framing header");
    }

    // --- Split response reassembly ---
    // Layout per fragment (Source format):
    //   int32 header (-2) | int32 id | byte total | byte number | short size | payload
    // The high bit of `id` indicates bzip2 compression, which modern servers
    // effectively never use; we reject it explicitly rather than mis-parse.
    auto parse_fragment =
        [](const std::vector<uint8_t>& pkt, uint8_t& total, uint8_t& number,
           std::vector<uint8_t>& payload) {
            ByteReader r(pkt);
            r.read_i32();  // -2
            const uint32_t id = r.read_u32();
            if (id & 0x80000000u) {
                throw ParseError("compressed split responses are not supported");
            }
            total = r.read_u8();
            number = r.read_u8();
            r.read_u16();  // size field, not needed for reassembly
            payload.assign(pkt.begin() + r.position(), pkt.end());
        };

    uint8_t total = 0, number = 0;
    std::vector<uint8_t> payload;
    parse_fragment(first, total, number, payload);

    std::vector<std::vector<uint8_t>> fragments(total);
    fragments[number] = std::move(payload);
    std::size_t received = 1;

    while (received < total) {
        std::vector<uint8_t> pkt = sock.recv();
        uint8_t t = 0, n = 0;
        std::vector<uint8_t> p;
        parse_fragment(pkt, t, n, p);
        if (n >= fragments.size()) throw ParseError("split fragment out of range");
        if (fragments[n].empty()) {
            fragments[n] = std::move(p);
            ++received;
        }
    }

    std::vector<uint8_t> joined;
    for (auto& frag : fragments) {
        joined.insert(joined.end(), frag.begin(), frag.end());
    }

    // The reassembled buffer itself carries a leading single-packet header.
    if (joined.size() < 4) throw ParseError("reassembled response too short");
    return std::vector<uint8_t>(joined.begin() + 4, joined.end());
}

// Sends `request`, and if the server answers with a challenge ('A'), echoes the
// challenge back appended to `request` and resends. Returns the final payload,
// positioned just past the response type byte, which is written to `out_type`.
std::vector<uint8_t> query_with_challenge(const std::string& host, uint16_t port,
                                          std::chrono::milliseconds timeout,
                                          std::vector<uint8_t> request,
                                          uint8_t& out_type) {
    UdpSocket sock(host, port, timeout);
    sock.send(request);
    std::vector<uint8_t> payload = receive_payload(sock);

    ByteReader r(payload);
    uint8_t type = r.read_u8();

    if (type == kResponseChallenge) {
        const uint32_t challenge = r.read_u32();
        // A2S_INFO sends the challenge appended to the full request; the
        // PLAYER/RULES requests carry a 4-byte challenge field which we
        // overwrite in place (last 4 bytes of the request).
        if (request.size() >= 5 && (request[4] == kRequestPlayer ||
                                    request[4] == kRequestRules)) {
            request.resize(5);
            append_u32(request, challenge);
        } else {
            append_u32(request, challenge);
        }
        sock.send(request);
        payload = receive_payload(sock);
        ByteReader r2(payload);
        type = r2.read_u8();
    }

    out_type = type;
    // Return payload positioned after the type byte for the caller to parse.
    return std::vector<uint8_t>(payload.begin() + 1, payload.end());
}

std::vector<uint8_t> make_header() {
    return {0xFF, 0xFF, 0xFF, 0xFF};
}

}  // namespace

A2SClient::A2SClient(std::string host, uint16_t port,
                     std::chrono::milliseconds timeout)
    : host_(std::move(host)), port_(port), timeout_(timeout) {}

ServerInfo A2SClient::info() {
    std::vector<uint8_t> request = make_header();
    request.push_back(kRequestInfo);
    const char* payload = "Source Engine Query";
    for (const char* p = payload; *p; ++p) request.push_back(static_cast<uint8_t>(*p));
    request.push_back(0);  // null terminator

    uint8_t type = 0;
    std::vector<uint8_t> body =
        query_with_challenge(host_, port_, timeout_, request, type);
    if (type != kResponseInfo) {
        throw ParseError("unexpected response type for A2S_INFO");
    }

    ByteReader r(body);
    ServerInfo si;
    si.protocol = r.read_u8();
    si.name = r.read_string();
    si.map = r.read_string();
    si.folder = r.read_string();
    si.game = r.read_string();
    si.app_id = r.read_u16();
    si.players = r.read_u8();
    si.max_players = r.read_u8();
    si.bots = r.read_u8();
    si.server_type = static_cast<char>(r.read_u8());
    si.environment = static_cast<char>(r.read_u8());
    si.visibility_private = r.read_u8() != 0;
    si.vac_secured = r.read_u8() != 0;

    // Extra Data Flag (EDF): optional trailing fields gated by a bitmask.
    if (r.remaining() >= 1) {
        const uint8_t edf = r.read_u8();
        if (edf & 0x80) {
            si.has_port = true;
            si.port = r.read_u16();
        }
        if (edf & 0x10) {
            si.has_steam_id = true;
            si.steam_id = r.read_u64();
        }
        if (edf & 0x40) {
            // SourceTV: port + name. Skipped here but consumed to stay aligned.
            r.read_u16();
            r.read_string();
        }
        if (edf & 0x20) {
            si.has_keywords = true;
            si.keywords = r.read_string();
        }
        if (edf & 0x01) {
            si.has_game_id = true;
            si.game_id = r.read_u64();
        }
    }
    return si;
}

std::vector<PlayerEntry> A2SClient::players() {
    std::vector<uint8_t> request = make_header();
    request.push_back(kRequestPlayer);
    append_u32(request, 0xFFFFFFFF);  // initial challenge placeholder

    uint8_t type = 0;
    std::vector<uint8_t> body =
        query_with_challenge(host_, port_, timeout_, request, type);
    if (type != kResponsePlayer) {
        throw ParseError("unexpected response type for A2S_PLAYER");
    }

    ByteReader r(body);
    const uint8_t count = r.read_u8();
    std::vector<PlayerEntry> out;
    out.reserve(count);
    for (uint8_t i = 0; i < count; ++i) {
        PlayerEntry p;
        p.index = r.read_u8();
        p.name = r.read_string();
        p.score = r.read_i32();
        p.duration_seconds = r.read_f32();
        out.push_back(std::move(p));
    }
    return out;
}

std::map<std::string, std::string> A2SClient::rules() {
    std::vector<uint8_t> request = make_header();
    request.push_back(kRequestRules);
    append_u32(request, 0xFFFFFFFF);

    uint8_t type = 0;
    std::vector<uint8_t> body =
        query_with_challenge(host_, port_, timeout_, request, type);
    if (type != kResponseRules) {
        throw ParseError("unexpected response type for A2S_RULES");
    }

    ByteReader r(body);
    const uint16_t count = r.read_u16();
    std::map<std::string, std::string> out;
    for (uint16_t i = 0; i < count; ++i) {
        std::string key = r.read_string();
        std::string value = r.read_string();
        out.emplace(std::move(key), std::move(value));
    }
    return out;
}

}  // namespace csq
