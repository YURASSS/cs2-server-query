# cs2-server-query

A small, dependency-free **C++17 library and CLI** for querying Source / CS2
game servers over the [A2S protocol](https://developer.valvesoftware.com/wiki/Server_queries)
(the same UDP protocol the Steam server browser uses).

It performs the modern challenge/response handshake, reassembles multi-part
(split) responses, and parses the `A2S_INFO`, `A2S_PLAYER` and `A2S_RULES`
replies into clean C++ structs.

```
$ csq-query 127.0.0.1:27015 all
Server info
  name        : My CS2 Server
  map         : de_dust2
  game        : Counter-Strike 2 (csgo)
  app id      : 730
  players     : 12/20 (bots: 0)
  type/os     : d/l
  vac         : secured

Players (12)
    0    1500  842s  player_one
    1     980  610s  player_two
  ...
```

## Why this exists

I built this to get hands-on with the binary protocol that sits in front of
every Source/CS2 dedicated server. The parsing core is a small bounds-checked
`ByteReader` over the raw datagram — the same approach I use professionally for
industrial binary formats (COMTRADE) and field protocols (Modbus, OPC UA),
applied here to game-server networking.

## Features

- `A2S_INFO`, `A2S_PLAYER`, `A2S_RULES` queries
- Automatic challenge/response handshake (required by modern servers)
- Split-packet reassembly
- Extra Data Flag (EDF) parsing: port, Steam ID, sv_tags, game ID
- Cross-platform: Winsock on Windows, POSIX sockets elsewhere
- Zero external dependencies, single static library
- Bounds-checked parsing — malformed or truncated packets throw, never crash

## Build

Requires CMake ≥ 3.16 and a C++17 compiler (GCC, Clang, or MSVC).

```bash
cmake -B build
cmake --build build
./build/csq-query <host:port> [info|players|rules|all]
```

## Library usage

```cpp
#include <csq/a2s.hpp>
#include <iostream>

int main() {
    csq::A2SClient client("127.0.0.1", 27015);

    csq::ServerInfo info = client.info();
    std::cout << info.name << " — " << info.map << "  "
              << int(info.players) << "/" << int(info.max_players) << "\n";

    for (const auto& p : client.players()) {
        std::cout << p.name << " : " << p.score << "\n";
    }
}
```

Link against the `csq` target from CMake:

```cmake
add_subdirectory(cs2-server-query)
target_link_libraries(your_app PRIVATE csq)
```

## Protocol notes

A2S is a request/reply UDP protocol. The wrinkles this library handles for you:

1. **Challenge/response.** Modern servers reply to the first request with a
   4-byte challenge number (header `'A'`). The client must echo it back. For
   `A2S_PLAYER`/`A2S_RULES` the challenge lives in a trailing 4-byte field; for
   `A2S_INFO` it is appended to the request payload.
2. **Split responses.** Large replies (e.g. `A2S_RULES` on a heavily-configured
   server) are fragmented across several datagrams with a `-2` framing header,
   a packet id, and total/index counters. They are collected and reassembled in
   order before parsing.
3. **EDF.** `A2S_INFO` carries an optional trailing bitmask gating extra fields.

## Limitations

- bzip2-compressed split responses are rejected with a clear error rather than
  decompressed. Modern servers effectively never use compression, so pulling in
  a bzip2 dependency for this edge case wasn't worth it.
- IPv4 only (matches real-world A2S endpoints).

## License

MIT — see [LICENSE](LICENSE).
