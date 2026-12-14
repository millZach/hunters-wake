#pragma once

#include "undertow/world.hpp"

namespace undertow {
inline constexpr int tickRate = 60, snapshotRate = 30;
inline constexpr float dt = 1.f / tickRate;
inline constexpr float eyeStanding = 1.63f, eyeLow = 1.01f;
inline constexpr int prepTicks = 45 * tickRate, huntTicks = 120 * tickRate;
// A mantle pulse trades contact for a short, conspicuous break in tracking.
inline constexpr int veilDuration = 84, veilRecovery = 20, veilCycle = 480;
inline constexpr int focusDuration = 69, focusGrace = 4;
inline constexpr float focusRange = 25.f;
inline constexpr int escapeWindow = 4*tickRate;
enum class Role : std::uint8_t { Cyborg, Alien };
enum class Phase : std::uint8_t { Waiting, Prepare, Hunt, Result };
enum Action : std::uint16_t {
    Sprint = 1, Crouch = 2, Interact = 4, Shelter = 8, Focus = 16, Jump = 32, Ready = 64
};
struct Input {
    std::uint32_t seq{};
    float forward{}, strafe{}, yaw{}, pitch{};
    std::uint16_t buttons{};
};
struct Hunter {
    Vec3 feet{}, velocity{}, shelter{};
    float yaw{}, pitch{}, focus{}; // focus is normalized progress towards a tag
    std::uint32_t ack{};
    std::uint16_t pulse{}; // ticks until the alien can initiate another pulse
    std::uint8_t grace{}, jumpWindow{}, groundWindow{}, escape{};
    Role role{};
    bool active{}, grounded{}, crouched{}, carrying{}, deployed{}, splashing{}, ready{}, recalled{}, aiming{};
};
inline bool veiled(const Hunter& p) { return p.pulse > veilCycle-veilDuration; }
inline bool recovering(const Hunter& p) { return p.pulse > veilCycle-veilDuration-veilRecovery; }
struct Match {
    std::uint32_t tick{}, round{1}, remaining{}, huntElapsed{};
    Phase phase{Phase::Waiting};
    std::int8_t winner{-1};
    float water{-0.25f};
    std::array<std::int8_t, 3> pickupOwner{-1, -1, -1};
    std::array<Hunter, 2> players{};
    std::array<std::uint16_t, 2> score{};
};
// Fixed ticks. These functions do no networking, disk access or presentation.
Match newMatch(const World&);
void step(const World&, Match&, const std::array<Input, 2>&);
void predict(const World&, const Match&, int seat, Hunter& player, const Input&);
bool contactEligible(const World&, const Match&, const Hunter& alien, const Hunter& cyborg);
bool lineOfSight(const World&, const Match&, Vec3 from, Vec3 to);
// Height of the nearest walkable surface for foot placement on ramps and slabs.
float supportOffset(const World&,const Match&,Vec3 floorPoint);
// Nearest available supply within reach, or -1. Identical for play, HUD and agents.
int nearbyPickup(const World&, const Match&, int seat);
bool canPlace(const World&, const Match&, int seat, Vec3& position);
enum class Tactic : std::uint8_t { Auto, Stalk, Rush, Flank, Ambush };
enum class Difficulty : std::uint8_t { Relaxed, Standard, Veteran };
struct PracticePlan {
    Tactic tactic{Tactic::Auto};
    Difficulty difficulty{Difficulty::Standard};
};
// Each player owns its own memory. No process-wide mutable navigation or RNG.
struct PracticePilot {
    std::uint32_t seed{1};
    Input sample(const World&, const Match&, int seat);
    void reset(std::uint32_t variation=1,PracticePlan plan={});
    Tactic policy() const {return tactic;}
    const char* activity() const {return intent;}
private:
    PracticePlan plan{};
    Tactic tactic{};
    std::uint32_t round{}, key{}, last{}, perceived{}, stimulus{}, nextPlan{}, nextScan{}, began{}, nextDecision{};
    std::uint32_t concealUntil{},coverCheck{};
    Vec3 memory{}, waypoint{}, goal{}, lastProgress{}, lastSample{},refuge{};
    std::vector<Vec3> path;
    std::size_t next{};
    unsigned leg{}, routeId{}, seenTicks{}, failures{};
    bool saw{}, heard{}, crossing{};
    const char* intent{"waiting"};
    Input previous{};
    void steer(const World&,const Match&,int,Input&,Vec3,bool sprint=true);
};
} // namespace undertow
