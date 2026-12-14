#pragma once

#include "undertow/match.hpp"
#include <algorithm>
#include <cmath>

namespace undertow::sim {
inline constexpr float radius = .32f, standing = 1.8f, low = 1.18f;
inline constexpr float eps = .0001f, stepHeight = .19f;
inline constexpr Vec3 coverHalf{1.2f, .825f, .375f};
inline constexpr float reach = 1.85f;
inline float height(const Hunter& p) { return p.crouched ? low : standing; }
inline Vec3 above(Vec3 v, float h) { v.y += h; return v; }
inline Vec3 eyes(const Hunter& p) { return above(bodyOrigin(p), p.crouched ? eyeLow : eyeStanding); }
inline float flatDistance(Vec3 a, Vec3 b) { return std::hypot(a.x-b.x, a.z-b.z); }
inline float top(const Collider& b, Vec3 p) {
    if (b.shape != Shape::Ramp) return b.hi.y;
    const bool x = std::abs(b.climb) == 1;
    float t = x ? (p.x-b.lo.x)/(b.hi.x-b.lo.x) : (p.z-b.lo.z)/(b.hi.z-b.lo.z);
    if (b.climb < 0) t = 1-t;
    return std::lerp(b.lo.y, b.hi.y, std::clamp(t, 0.f, 1.f));
}
inline bool overlaps(const Collider& b, Vec3 p, float rx = radius, float rz = radius) {
    return p.x+rx > b.lo.x+eps && p.x-rx < b.hi.x-eps &&
           p.z+rz > b.lo.z+eps && p.z-rz < b.hi.z-eps;
}
inline Collider cover(Vec3 p) {
    return {{p.x-coverHalf.x,p.y,p.z-coverHalf.z},
            {p.x+coverHalf.x,p.y+2*coverHalf.y,p.z+coverHalf.z}};
}
template<class F> void eachSolid(const World& w, const Match& m, F f) {
    for (const auto& b : w.solids) f(b);
    for (const auto& p : m.players) if (p.deployed) f(cover(p.shelter));
}
inline bool north(const World& w, int seat) { return w.spawns[seat].feet.z < w.divideZ; }
inline bool homeSide(const World& w, int seat, float z, float margin) {
    return north(w, seat) ? z+margin <= w.divideZ : z-margin >= w.divideZ;
}
Collider bounds(const World&);
bool fits(const World&, const Match&, Vec3 feet, float h);
bool focused(const World&, const Match&, const Hunter& cyborg, const Hunter& alien);
} // namespace undertow::sim
