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
    // Horizontal speeds are bounded to < 0.12 m/tick, well below the diameter.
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
void predict(const World& w, const Match& m, int seat, Hunter& p, const Input& input) {
    using namespace sim;
    if (seat < 0 || seat > 1 || !p.active) return;
    if (std::isfinite(input.yaw)) p.yaw = input.yaw;
    if (std::isfinite(input.pitch)) p.pitch = std::clamp(input.pitch,-1.56f,1.56f);
    if (m.phase != Phase::Prepare && m.phase != Phase::Hunt) return;

    p.crouched = (input.buttons & Crouch) || (p.crouched && !fits(w,m,p.feet,standing));
    const bool running = !p.crouched && (input.buttons & Sprint);
    const float waterDepth = std::clamp((m.water-p.feet.y)/.75f,0.f,1.f);
    const float speed = (p.crouched ? 2.25f : running ? maxSpeed : 4.25f)*(1-.42f*waterDepth);
    const float f = axis(input.forward), s = axis(input.strafe);
    const float scale = speed/std::max(1.f,std::hypot(f,s));
    const float dx = scale*(std::sin(p.yaw)*f+std::cos(p.yaw)*s)-p.velocity.x;
    const float dz = scale*(-std::cos(p.yaw)*f+std::sin(p.yaw)*s)-p.velocity.z;
    const float accel = (p.grounded ? 43.f : 13.f)*dt;
    const float blend = accel/std::max(accel,std::hypot(dx,dz));
    p.velocity.x += blend*dx;
    p.velocity.z += blend*dz;
    // Keep the collision step bounded even when predicting from a corrected velocity.
    const float limit = maxSpeed/std::max(maxSpeed,std::hypot(p.velocity.x,p.velocity.z));
    p.velocity.x *= limit;
    p.velocity.z *= limit;
    if (p.grounded && !p.crouched && (input.buttons & Jump)) {
        p.velocity.y = 6.45f;
        p.grounded = false;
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
