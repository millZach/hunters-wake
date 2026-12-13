#pragma once

#include "undertow/world.hpp"

namespace undertow {
inline constexpr int tickRate = 60, snapshotRate = 30;
inline constexpr float dt = 1.f / tickRate;
inline constexpr float eyeStanding = 1.63f, eyeLow = 1.01f;
inline constexpr int prepTicks = 45 * tickRate, huntTicks = 120 * tickRate;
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
    Role role{};
    bool active{}, grounded{}, crouched{}, carrying{}, deployed{}, splashing{}, ready{};
};
struct Match {
    std::uint32_t tick{}, round{1}, remaining{};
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
bool lineOfSight(const World&, const Match&, Vec3 from, Vec3 to);
// Nearest available supply within reach, or -1. Identical for play, HUD and agents.
int nearbyPickup(const World&, const Match&, int seat);
bool canPlace(const World&, const Match&, int seat, Vec3& position);
Input practiceInput(const World&, const Match&, int seat);
} // namespace undertow
