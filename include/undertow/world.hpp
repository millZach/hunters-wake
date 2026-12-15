#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>

namespace undertow {
// Metres. Y is up. Yaw 0 faces -Z, increasing clockwise towards +X. Pitch up is positive.
struct Vec3 { float x{}, y{}, z{}; };
struct Spawn { Vec3 feet{}; float yaw{}; };
enum class Shape : std::uint32_t { Solid, Ramp, OpenRail };
struct Collider {
    Vec3 lo{}, hi{};
    Shape shape{Shape::Solid};
    // For a ramp, the walkable plane climbs from lo.y to hi.y along this axis.
    // +1 = positive X, -1 = negative X, +2 = positive Z, -2 = negative Z.
    std::int32_t climb{};
};
inline constexpr unsigned supplyCount=5;
struct Island;
struct World {
    std::uint64_t fingerprint{}; // Full content pair, including the visible scene.
    std::uint64_t mapId{};       // Playable geometry and markers, independent of cosmetics.
    float divideZ{-2.0f};
    std::array<Spawn, 2> spawns{};
    std::array<Vec3, supplyCount> pickups{};
    Vec3 beacon{1.8f,3.6f,-2.f};
    std::vector<Collider> solids;
    // Opaque overhead faces that can be seen from higher island terrain.
    using RoofFace=std::array<Vec3,3>;
    std::vector<RoofFace> roofs;
    std::vector<std::uint8_t> leafArea; // Foliage density for the island, shared across matches.
    std::shared_ptr<const Island> land;
};
// Throws std::runtime_error if the cooked content is invalid.
World readWorld(const std::filesystem::path& path);
} // namespace undertow
