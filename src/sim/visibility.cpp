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
    if(w.land) {
        if(!w.land->clearGround(from,to))return false;
        // Visit short sections of a long diagonal instead of searching
        // every tree inside the bounding rectangle of the whole trace.
        const float dx=to.x-from.x,dz=to.z-from.z;
        const int n=1+int(std::max(std::abs(dx),std::abs(dz))/Island::chunk);
        for(int i=0;i<n;++i) {
            const float t=(i+.5f)/n;
            bool hit=false;
            w.land->nearby({from.x+t*dx,0,from.z+t*dz},std::abs(dx)*.5f/n+.001f,
                           std::abs(dz)*.5f/n+.001f,[&](const Island::Cell& c) {
                for(auto id:c.solids)if(blocked(w.land->trunks[id])){hit=true;break;}
            });
            if(hit)return false;
        }
    }
    for (const auto& b : w.solids) if (blocked(b)) return false;
    for (const auto& p : m.players) if (p.deployed && blocked(sim::cover(p.shelter))) return false;
    if(m.wild)for(const auto& row:m.field.walls)for(const auto& wall:row)
        if(wall.active&&blocked(sim::cover(wall.at)))return false;
    return true;
}
} // namespace undertow
