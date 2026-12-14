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
// The practice clock belongs to the server. A pause is transport state
// only and never appears as artificial simulation ticks in a recording.
enum class MatchClock : std::uint8_t { Duel, Practice, Paused };
struct Snapshot { Match match; int seat{}; MatchClock clock{}; };
class Peer {
public:
    Peer(std::uint64_t mapFingerprint, NetworkOptions);
    ~Peer();
    Peer(const Peer&) = delete;
    Peer& operator=(const Peer&) = delete;
    void send(const Input&,bool guide=false);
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
