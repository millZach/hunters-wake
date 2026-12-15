#pragma once
#include "view.hpp"
#include "telemetry.hpp"
#include "tick_buttons.hpp"
#include "undertow/network.hpp"
#include <deque>

namespace undertow {
class Play {
public:
    Play(const World&,NetworkOptions,Telemetry* = nullptr);
    void turn(float dx,float dy);
    void steer(float heading,float elevation);
    void update(float realSeconds, Input input, View&,bool pulsePressed=false);
    bool connected() const {return joined;}
    const Match& confirmed() const {return state;}
    const Hunter& localMotion() const {return predicted;}
    int player() const {return seat;}
private:
    const World& world;
    Peer peer;
    Telemetry* stats{};
    Match state,projected;
    unsigned lookahead{};
    Hunter predicted{};
    struct Remote {Hunter pose;float seconds;};
    std::deque<Input> pending;
    std::deque<Remote> remote;
    glm::vec3 error{},lastPosition{},finishFrom{};
    float finishSpan{},finishOffset{};
    bool freeLook{};
    float time{},accumulator{},yaw{},pitch{},eyeHeight{eyeStanding},blend{},feedback{},clockOffset{},stride{};
    unsigned seq{};
    TickButtons buttons;
    int seat{};
    bool joined{};
    void confirm(const Snapshot&);
    void advance(const Input&);
    Hunter interpolate() const;
};
} // namespace undertow
