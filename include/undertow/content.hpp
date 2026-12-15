#pragma once
#include "undertow/world.hpp"
#include <algorithm>
#include <span>
#include <string>

namespace undertow {
// The scene file is client-only. The world file is all the server has to load.
struct Vertex {
    Vec3 position, normal;
    std::uint32_t color, material;
    std::uint32_t joints{}, weights{};  // Four uint8 rig indices and normalized weights
    std::array<std::uint16_t,2> uv{};  // UNORM16 atlas coordinates or a one-based grip index
};
static_assert(sizeof(Vertex) == 44);
// Hands and the soft skin at the wrist have no atlas. The overlapping
// forearm scales do, so keep the same material/joint test in scene.hlsl.
constexpr bool gripLane(const Vertex& v) {
    const auto joint=v.joints&255u;
    return joint==8 || joint==12 || (v.material==31 && (joint==7 || joint==11));
}
constexpr std::uint32_t gripIndex(const Vertex& v) {
    return gripLane(v)?v.uv[0]|(std::uint32_t(v.uv[1])<<16):0;
}
// Absolute bind-space endpoints, packed as four float4s for the vertex shader.
struct GripPose {
    Vec3 position;float pad0{};
    Vec3 normal;float pad1{};
};
struct Grip { GripPose fold,grasp; };
static_assert(sizeof(Grip)==64);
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
    std::vector<Grip> grips;
};
inline Vec3 gripPosition(const Scene& scene,const Vertex& v,float amount) {
    const auto index=gripIndex(v);
    if(amount>=0 || !index || index>scene.grips.size())return v.position;
    const auto& g=scene.grips[index-1];
    const float t=std::min(-2.f*amount,2.f);
    const Vec3 a=t<=1?v.position:g.fold.position,b=t<=1?g.fold.position:g.grasp.position;
    const float u=t<=1?t:t-1;
    return {a.x+(b.x-a.x)*u,a.y+(b.y-a.y)*u,a.z+(b.z-a.z)*u};
}
std::uint64_t writeContent(const std::filesystem::path& path, const World&, const Scene&);
Scene readScene(const std::filesystem::path& path, std::uint64_t fingerprint);
} // namespace undertow
