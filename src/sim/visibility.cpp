#include <Jolt/Jolt.h>
#include <Jolt/Geometry/RayAABox.h>
#include "geometry.hpp"

namespace undertow {
namespace {
JPH::Vec3 jolt(Vec3 p) { return {p.x,p.y,p.z}; }
}

bool lineOfSight(const World& w, const Match& m, Vec3 from, Vec3 to) {
    const auto origin = jolt(from);
    const JPH::RayInvDirection ray(jolt(to)-origin);
    auto blocked = [&](const Collider& box) {
        // Guardrails keep feet on the stairs, but are open to sight and focus.
        if (box.shape == Shape::OpenRail) return false;
        float first, last;
        JPH::RayAABox(origin,ray,jolt(box.lo),jolt(box.hi),first,last);
        if (first > 1 || last < 0) return false;
        if (box.shape == Shape::Solid) return true;
        // The ramp is a clipped box. Height relative to its plane is linear
        // along the segment, so only the two clipped endpoints are needed.
        auto below = [&](float t) {
            Vec3 p{sim::math::lerp(from.x,to.x,t),sim::math::lerp(from.y,to.y,t),sim::math::lerp(from.z,to.z,t)};
            return p.y <= sim::top(box,p);
        };
        return below(std::max(0.f,first)) || below(std::min(1.f,last));
    };
    for (const auto& b : w.solids) if (blocked(b)) return false;
    for (const auto& p : m.players) if (p.deployed && blocked(sim::cover(p.shelter))) return false;
    return true;
}
} // namespace undertow
