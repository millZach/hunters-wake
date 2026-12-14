#pragma once
#include "undertow/match.hpp"
#include <iosfwd>
#include <functional>
#include <string>
#include <string_view>

namespace undertow {
// Exact post-transport commands for one second or less of a live match.
// Network diagnostics and offline agents share the same versioned input format.
using FrameInputs = std::array<Input,2>;
std::string encodeRecording(const World&, const Match& end, const std::vector<FrameInputs>&,
                            bool firstBlock);

// An isolated, fixed-tick match. One JSON command in, one JSON response out.
// No window, socket, wall clock or live server is involved.
class Session {
public:
    explicit Session(const World&);
    // Optionally write the actual two-seat inputs and state checks as JSON Lines.
    std::string execute(std::string_view line, std::ostream* frozen=nullptr);
    void replay(std::istream& commands);
    // Optional observation after each authoritative step, used for offline audio.
    std::function<void(const Match&)> onTick;
    const Match& match() const {return state;}
private:
    const World& world;
    Match state;
    std::array<PracticePilot,2> pilots{};
    std::uint32_t seed{1};
    // Optional delayed pilot observations for deterministic balance trials.
    std::vector<Match> history;
    std::size_t cursor{},available{};
    void reset(std::uint32_t variation=1);
};
} // namespace undertow
