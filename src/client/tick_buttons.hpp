#pragma once
#include "undertow/match.hpp"
#include <utility>

namespace undertow {
// Mouse and pad share primary and secondary controls. A tap can begin
// Mantle's committed reach. Kestrel tracks only for actual held ticks.
inline void huntControls(Input& cmd,Role role,bool tapped,bool secondary) {
    if(role!=Role::Alien)return;
    if(tapped || (cmd.buttons&Focus))cmd.buttons|=Strike;
    cmd.buttons&=~Focus;
    if(secondary)cmd.buttons|=Focus;
}

// A render frame can cover no simulation step or several. Preserve taps
// until the first step while continuous controls follow the latest sample.
struct TickButtons {
    static constexpr std::uint16_t single = Interact|Shelter|Ready|Jump;
    std::uint16_t pending{},held{};

    void sample(std::uint16_t buttons, bool pressed, bool mantle) {
        pending |= buttons&single;
        if(mantle && (pressed || ((buttons&Focus) && !(held&Focus))))pending|=Focus;
        if(mantle && (buttons&Strike) && !(held&Strike))pending|=Strike;
        held=std::uint16_t(buttons&~single);
    }
    std::uint16_t take() {return held|std::exchange(pending,0);}
};
} // namespace undertow
