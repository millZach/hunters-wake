#pragma once
#include "undertow/world.hpp"
#include <span>
#include <string>

namespace undertow {
// The scene file is client-only. The world file is all the server has to load.
struct Vertex {
    Vec3 position, normal;
    std::uint32_t color, material;
    std::uint32_t joints{}, weights{};  // Four uint8 rig indices and normalized weights
    std::array<std::uint16_t,2> uv{};  // Authored atlas coordinates, UNORM16
};
static_assert(sizeof(Vertex) == 44);
inline constexpr unsigned jointCount=21;
using BindPose=std::array<Vec3,jointCount>;
enum Asset : std::uint32_t {
    Station, CyborgBody, AlienBody, Supply, Cover, Barrier,
    EchoPod, SteelVane, ShellVane, PowerCell, AnchorLock, SupplyWell, WellDoor, Prism, Spur, RookBody, SailBody,
    Fir0B, Fir0N, Fir1B, Fir1N, Fir2B, Fir2N,
    Cedar0B, Cedar0N, Cedar1B, Cedar1N, Cedar2B, Cedar2N,
    Pine0B, Pine0N, Pine1B, Pine1N, Pine2B, Pine2N,
    Snag0B, Snag1B, Snag2B,
    Crag,
    CragFar, BrackenA, BrackenB, BrushA, BrushB, Tuft, Scree,
    Camp, Wood, Fibre, Glass, Ring,
    BearBody, BearHead, BearJaw, BearFL, BearFR, BearBL, BearBR, Orison, Undertide, Rainbreak,
    Orrery, Sundial, Corolla, Nacre, Ravel, HallSteps, Bower,
    GloamBody, GloamHead, GloamJaw, GloamTail, GloamFL, GloamFR, GloamBL, GloamBR,
    RatchetBody, RatchetHead, RatchetJaw, RatchetFL, RatchetFR, RatchetBL, RatchetBR, AssetCount
};
static_assert(WellDoor==12); // Shutter travel in scene.hlsl
inline constexpr std::array hunterBodies{CyborgBody,AlienBody,RookBody,SailBody};
constexpr int rigIndex(Asset a) {
    return a==CyborgBody||a==RookBody?0:a==AlienBody||a==SailBody?1:-1;
}
struct Draw { std::uint32_t first{}, count{}; };
struct Scene {
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
    std::array<Draw, AssetCount> draws{};
    std::array<BindPose,2> bind{};
    Draw tributary{}; // Derived on load for the island. No entry in the station asset table.
    std::uint32_t stationCore{}; // index count before the practice-only horizon
};
std::uint64_t writeContent(const std::filesystem::path& path, const World&, const Scene&);
Scene readScene(const std::filesystem::path& path, std::uint64_t fingerprint);
} // namespace undertow
