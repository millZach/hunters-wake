#pragma once

#include "undertow/match.hpp"
#include <memory>
#include <optional>
#include <string>
#include <stdexcept>
#include <string_view>

namespace undertow {
inline constexpr std::uint16_t defaultPort = 27631;
// Local-only transport. One Peer OR one server per process.
struct NetworkOptions {
    std::uint16_t port{defaultPort};
    bool practice{}, impaired{}, startAlien{};
    Difficulty difficulty{Difficulty::Standard};
    std::uint32_t seed{1};
    Roster roster{};
    void select(std::wstring_view first,std::wstring_view second) {
        auto choose=[&](std::wstring_view name) {
            if(name==L"kestrel"||name==L"rook"){roster.rook=name==L"rook";return false;}
            if(name==L"mantle"||name==L"sail"){roster.sail=name==L"sail";return true;}
            throw std::invalid_argument("Choose kestrel, rook, mantle or sail");
        };
        startAlien=choose(first);
        if(!second.empty() && startAlien==choose(second))
            throw std::invalid_argument("Choose one cyborg and one alien");
    }
    std::wstring_view hunter(bool alien) const {
        return alien?(roster.sail?L"sail":L"mantle"):(roster.rook?L"rook":L"kestrel");
    }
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
