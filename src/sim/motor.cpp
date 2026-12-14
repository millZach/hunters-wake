#include "geometry.hpp"

namespace undertow::sim {

Collider bounds(const World& w) {
    // The base slab defines the playable perimeter, independent of decorative walls.
    Collider base{{-15,-1,-24},{21,0,20}};
    float largest = 0;
    for (const auto& b : w.solids) {
        if (b.shape != Shape::Solid || b.hi.y > std::min(w.spawns[0].feet.y,w.spawns[1].feet.y)+.05f ||
            !overlaps(b,w.spawns[0].feet,0,0) || !overlaps(b,w.spawns[1].feet,0,0)) continue;
        const float area = (b.hi.x-b.lo.x)*(b.hi.z-b.lo.z);
        if (area > largest) { largest = area; base = b; }
    }
    return base;
}

bool fits(const World& w, const Match& m, Vec3 feet, float h) {
    bool free = true;
    eachSolid(w,m,[&](const Collider& b) {
        if (overlaps(b,feet) && feet.y < top(b,feet)-eps && feet.y+h > b.lo.y+eps)
            free = false;
    });
    return free;
}

namespace {
constexpr float stepHeight = .19f, maxSpeed = 6.6f;

// Use the centre sample while crossing the join between a ramp and a landing.
// Otherwise the leading edge of the footprint would hit the slab a radius early.
float surface(const World& w, const Collider& b, Vec3 feet) {
    if (b.shape == Shape::Ramp) return top(b,feet);
    if (overlaps(b,feet,0,0)) return b.hi.y;
    for (const auto& r : w.solids)
        if (r.shape == Shape::Ramp && std::abs(r.hi.y-b.hi.y) < eps &&
            overlaps(r,feet,0,0) && top(r,feet) > b.hi.y-stepHeight)
            return top(r,feet);
    return b.hi.y;
}

void slide(const World& w, const Match& m, Hunter& p, bool x, float delta,
           float minCoord, float maxCoord) {
    if (delta == 0) return;
    Vec3 next = p.feet;
    auto& coord = x ? next.x : next.z;
    const float start = coord;
    coord = std::clamp(start+delta,minCoord+radius,maxCoord-radius);
    // Horizontal speeds are bounded to < 0.14 m/tick, well below the diameter.
    // Resolve each crossed face and retain the tangential component.
    eachSolid(w,m,[&](const Collider& b) {
        if (!overlaps(b,next) || b.lo.y >= next.y+height(p)-eps) return;
        const float y = surface(w,b,next);
        if (y <= next.y+eps) return;
        if (p.grounded && y-next.y <= stepHeight) {
            bool clear = true;
            Vec3 raised{next.x,y,next.z};
            eachSolid(w,m,[&](const Collider& ceiling) {
                if (overlaps(ceiling,raised) && ceiling.lo.y >= next.y+height(p)-eps &&
                    ceiling.lo.y < y+height(p)-eps) clear = false;
            });
            if (clear) return;
        }
        const float edge = delta > 0 ? (x ? b.lo.x : b.lo.z)-radius
                                     : (x ? b.hi.x : b.hi.z)+radius;
        coord = delta > 0 ? std::max(start,edge) : std::min(start,edge);
    });
    if (std::abs(coord-start-delta) > eps) (x ? p.velocity.x : p.velocity.z) = 0;
    p.feet = next;
}

void vertical(const World& w, const Match& m, Hunter& p, float base) {
    const float y = p.feet.y;
    const float margin = p.grounded ? stepHeight : eps;
    float floor = base, ceiling = 1e6f;
    eachSolid(w,m,[&](const Collider& b) {
        if (!overlaps(b,p.feet)) return;
        const float s = surface(w,b,p.feet);
        if (s <= y+margin) floor = std::max(floor,s);
        if (b.lo.y >= y+height(p)-eps) ceiling = std::min(ceiling,b.lo.y-height(p));
    });
    p.velocity.y = std::max(-30.f,p.velocity.y-19.f*dt);
    p.feet.y += p.velocity.y*dt;
    if (p.feet.y > ceiling) { p.feet.y = ceiling; p.velocity.y = 0; }
    p.grounded = p.velocity.y <= 0 && p.feet.y <= floor+margin;
    if (p.grounded) { p.feet.y = floor; p.velocity.y = 0; }
}

float axis(float value) { return std::isfinite(value) ? std::clamp(value,-1.f,1.f) : 0.f; }
} // namespace
} // namespace undertow::sim

namespace undertow {
float supportOffset(const World& w,const Match& m,Vec3 point) {
    using namespace sim;
    float offset=-.34f;
    eachSolid(w,m,[&](const Collider& b){
        if(b.shape==Shape::OpenRail || !overlaps(b,point,0,0))return;
        const float d=top(b,point)-point.y;
        if(d<=.31f && d>offset)offset=d;
    });
    return std::max(-.16f,offset);
}

void predict(const World& w, const Match& m, int seat, Hunter& p, const Input& input) {
    using namespace sim;
    if (seat < 0 || seat > 1 || !p.active) return;
    if (std::isfinite(input.yaw)) p.yaw = input.yaw;
    if (std::isfinite(input.pitch)) p.pitch = std::clamp(input.pitch,-1.56f,1.56f);
    if (m.phase != Phase::Prepare && m.phase != Phase::Hunt) return;

    p.crouched = (input.buttons & Crouch) || (p.crouched && !fits(w,m,p.feet,standing));
    p.aiming=p.role==Role::Cyborg && (input.buttons & Focus) && m.phase==Phase::Hunt;
    if (p.escape) --p.escape;
    if (p.pulse) --p.pulse;
    if (m.phase == Phase::Hunt && p.role == Role::Alien && !p.pulse && (input.buttons & Focus))
        p.pulse = veilCycle;
    const bool running = !p.crouched && (input.buttons & Sprint);
    const float waterDepth = std::clamp((m.water-p.feet.y)/.75f,0.f,1.f);
    const float runSpeed = veiled(p) ? 8.15f : maxSpeed;
    // Mantle's splayed feet hold traction on the flooded apron. Kestrel
    // keeps a safe line from above at the cost of giving up the short route.
    const float drag = (p.role==Role::Alien ? .158f : .42f)*waterDepth;
    const float f = axis(input.forward), s = axis(input.strafe);
    const float length=std::hypot(f,s);
    const float heading=length>.001f?f/length:1.f;
    // A backpedal cannot match a forward sprint. Turning to run is faster,
    // but gives up sight of the other player. Smoothly interpolate strafing.
    const float pace=running?runSpeed:4.25f;
    const float lateral=running?5.45f:4.02f;
    const float directional=heading>=0?std::lerp(lateral,pace,heading):
                                         std::lerp(lateral,3.10f,-heading);
    const float speed=(p.crouched?2.25f:p.aiming?std::min(directional,3.16f):directional)*(1-drag);
    const float scale = speed/std::max(1.f,length);
    const float dx = scale*(std::sin(p.yaw)*f+std::cos(p.yaw)*s)-p.velocity.x;
    const float dz = scale*(-std::cos(p.yaw)*f+std::sin(p.yaw)*s)-p.velocity.z;
    const float accel = (p.grounded ? 43.f : 13.f)*dt;
    const float blend = accel/std::max(accel,std::hypot(dx,dz));
    p.velocity.x += blend*dx;
    p.velocity.z += blend*dz;
    // Keep the collision step bounded even when predicting from a corrected velocity.
    const float limit = runSpeed/std::max(runSpeed,std::hypot(p.velocity.x,p.velocity.z));
    p.velocity.x *= limit;
    p.velocity.z *= limit;
    // Remember a press just before landing and permit a late takeoff at a ledge.
    // Clearing both windows at launch prevents an accidental second jump.
    if (p.grounded) p.groundWindow = 5;
    else if (p.groundWindow) --p.groundWindow;
    if (input.buttons & Jump) p.jumpWindow = 7;
    else if (p.jumpWindow) --p.jumpWindow;
    if (p.jumpWindow && p.groundWindow && !p.crouched) {
        p.jumpWindow = p.groundWindow = 0;
        p.velocity.y = 6.45f;
        p.grounded = false;
    }
    // Share the remaining space equally on the contact normal. Keep all of
    // the motion around the other body, even while tags are disabled. Use
    // the same constraint on a local prediction and a server tick.
    const auto& rival=m.players[1-seat];
    const float rx=rival.feet.x-p.feet.x,rz=rival.feet.z-p.feet.z;
    constexpr float separation=.80f;
    if (rival.active && rx*rx+rz*rz<1.21f &&
        rival.feet.y < p.feet.y+height(p) && p.feet.y < rival.feet.y+height(rival)) {
        const float distance=std::hypot(rx,rz);
        const float nx=distance>eps?rx/distance:(seat?1.f:-1.f);
        const float nz=distance>eps?rz/distance:0.f;
        const float closing=nx*p.velocity.x+nz*p.velocity.z;
        const float allowed=std::max(-2.4f,(distance-separation)*(.5f/dt));
        if (closing>allowed) {
            p.velocity.x-=(closing-allowed)*nx;
            p.velocity.z-=(closing-allowed)*nz;
        }
    }
    auto base = bounds(w);
    if (m.phase == Phase::Prepare) {
        if (north(w,seat)) base.hi.z = w.divideZ;
        else base.lo.z = w.divideZ;
    }
    slide(w,m,p,true,p.velocity.x*dt,base.lo.x,base.hi.x);
    slide(w,m,p,false,p.velocity.z*dt,base.lo.z,base.hi.z);
    vertical(w,m,p,base.hi.y);
    p.splashing = p.grounded && running && p.feet.y < m.water &&
                  std::hypot(p.velocity.x,p.velocity.z) > 1.f;
}
} // namespace undertow
