#pragma once
#include "undertow/match.hpp"
#include <iosfwd>
#include <string>
#include <string_view>

namespace undertow {
// An isolated, fixed-tick match. One JSON command in, one JSON response out.
// No window, socket, wall clock or live server is involved.
class Session {
public:
    explicit Session(const World&);
    std::string execute(std::string_view line);
    void replay(std::istream& commands);
    const Match& match() const {return state;}
private:
    const World& world;
    Match state;
    void reset();
};
} // namespace undertow
