#pragma once
#include "undertow/world.hpp"

namespace undertow {
// Plain fixed-size simulation state. Only the island sends this extension.
// A cache bit is shared by both hunters. A reused slot has no stale owner.
inline constexpr unsigned herdSize=10,worksPerHunter=2;
// Den order belongs to the island survey. Replays and packets keep stable
// creature IDs. Both species share the same compact animation and event state.
inline constexpr unsigned outerDens=6;
constexpr bool isGloam(unsigned den) {return den>=outerDens&&den<herdSize;}
inline constexpr unsigned bagLimit=16;
enum class FieldEvent : std::uint8_t {
    None, Wood, Fibre, Glass, Shelter, Ward, Bind, Mended, Lured, Evolved,
    Shortage, NeedCamp, Blocked, Full, Snared, Freed, Wildlife, Guarded,
    Wounded, Landed, Returned, Empty, Protected, Pulse, Tripped, Defeated, Bound
};
enum class Bond : std::uint8_t { None, Power, Stealth };
struct Pack {
    std::array<std::uint8_t,3> goods{};
    std::uint8_t health{100},shade{},cooldown{},wound{},hit{},snared{};
    std::uint8_t eventTime{},serial{},harvests{},crafted{},defeated{};
    FieldEvent event{};
    Bond bond{};
    bool scoped{};
    bool bonded() const {return bond!=Bond::None;}
    bool empowered() const {return bond==Bond::Power;}
    bool hushed() const {return bond==Bond::Stealth;}
    // A partially charged focus belongs to one target. A switch always
    // breaks the track, including between two different predators.
    std::int8_t target{-1};
};
struct Works {
    Vec3 at{};
    bool active{};
};
// Radians per metre. Following a lure uses the same gait as a chase.
constexpr float predatorStride(int target) {return target==-1?4.91f:3.76f;}
struct Shorebear {
    Vec3 feet{};
    float yaw{},stride{};
    std::uint8_t health{100},warn{},rest{},bound{},recoil{};
    std::int8_t target{-1};
    bool claimed{};
};
struct Wilderness {
    std::array<std::uint32_t,4> taken{};
    std::array<std::array<Works,worksPerHunter>,2> walls{},rings{};
    std::array<Shorebear,herdSize> bears{};
    bool collected(unsigned i) const {return (taken[i/32]&(1u<<(i%32)))!=0;}
    void collect(unsigned i) {taken[i/32]|=1u<<(i%32);}
};
} // namespace undertow
