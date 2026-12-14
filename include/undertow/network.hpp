#pragma once

#include "undertow/match.hpp"
#include <memory>
#include <optional>
#include <string>

namespace undertow {
inline constexpr std::uint16_t defaultPort = 27631;
// Local-only transport. One Peer OR one server per process.
struct NetworkOptions {
    std::uint16_t port{defaultPort};
    bool practice{}, impaired{}, startAlien{};
    Difficulty difficulty{Difficulty::Standard};
    std::uint32_t seed{1};
};
struct Snapshot { Match match; int seat{}; };
class Peer {
public:
    Peer(std::uint64_t mapFingerprint, NetworkOptions);
    ~Peer();
    Peer(const Peer&) = delete;
    Peer& operator=(const Peer&) = delete;
    void send(const Input&);
    std::optional<Snapshot> poll(); // latest valid snapshot, nonblocking
    const std::string& status() const; // connection/rejection status for display
    bool failed() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
// Server main receives --map <path> --port <number> [--practice] [--impaired]
// [--exit-when-empty]. Clients connect to 127.0.0.1 only.
} // namespace undertow
