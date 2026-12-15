#include "geometry.hpp"
#include "undertow/field.hpp"

namespace undertow::sim {

Collider bounds(const World& w) {
    // The base slab defines the playable perimeter, independent of decorative walls.
    if(w.land)return {{Island::minX,-16,Island::minZ},{-Island::minX,0,-Island::minZ}};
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
    bool free = !w.land || (w.land->elevation(feet.x,feet.z)<=feet.y+eps && w.land->open(feet,radius));
    localSolid(w,m,feet,radius,[&](const Collider& b) {
        if (overlaps(b,feet) && feet.y < top(b,feet)-eps && feet.y+h > b.lo.y+eps)
            free = false;
    });
    return free;
}

namespace {
constexpr float maxSpeed = 6.6f;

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
    // Horizontal speeds are bounded to < 0.15 m/tick, well below the diameter.
    // Resolve each crossed face and retain the tangential component.
    if(w.land) {
        const auto ground=w.land->elevation(next.x,next.z);
        const float leading=delta>0?radius:-radius;
        const bool steep=x?(w.land->cliff(next.x+leading,next.z-radius)||w.land->cliff(next.x+leading,next.z+radius)):
                           (w.land->cliff(next.x-radius,next.z+leading)||w.land->cliff(next.x+radius,next.z+leading));
        if(steep || ground<shallows || (ground>p.feet.y+stepHeight &&
           ground>w.land->elevation(p.feet.x,p.feet.z)+stepHeight))coord=start;
    }
    localSolid(w,m,next,radius,[&](const Collider& b) {
        if (!overlaps(b,next) || b.lo.y >= next.y+height(p)-eps) return;
        const float y = surface(w,b,next);
        if (y <= next.y+eps) return;
        if (p.grounded && y-next.y <= stepHeight) {
            bool clear = true;
            Vec3 raised{next.x,y,next.z};
            localSolid(w,m,next,radius,[&](const Collider& ceiling) {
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
    localSolid(w,m,p.feet,radius,[&](const Collider& b) {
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
Vec3 bodyOrigin(const Hunter& p) {
    if(!p.vault)return p.feet;
    const float t=1.f-float(p.vault)/vaultTicks;
    auto ease=[](float x){x=std::clamp(x,0.f,1.f);return x*x*(3.f-2.f*x);};
    const auto& a=p.vaultFrom;
    const auto& b=p.vaultTo;
    const float forward=ease((t-.153f)/.847f);
    return {sim::math::lerp(a.x,b.x,forward),sim::math::lerp(a.y,b.y,ease(t)),sim::math::lerp(a.z,b.z,forward)};
}

bool vaultTarget(const World& w,const Match& m,int seat,const Hunter& p,Vec3& destination) {
    using namespace sim;
    if(!p.active || !p.grounded || p.crouched || p.vault || sidestepping(p) || veiled(p) ||
       (m.phase!=Phase::Prepare && m.phase!=Phase::Hunt))return false;
    const auto base=bounds(w);
    const float dx=sim::math::sin(p.yaw),dz=-sim::math::cos(p.yaw);
    const auto front=[&](float distance) {
        return Vec3{p.feet.x+dx*distance,p.feet.y,p.feet.z+dz*distance};
    };
    const auto reachPoint=front(.75f);
    auto landing=front(1.035f);
    if(landing.x<base.lo.x+radius || landing.x>base.hi.x-radius ||
       landing.z<base.lo.z+radius || landing.z>base.hi.z-radius ||
       (m.phase==Phase::Prepare && !homeSide(w,seat,landing.z,radius)))return false;
    for(const auto& b:w.solids) {
        const float rise=b.hi.y-p.feet.y;
        if(b.shape!=Shape::Solid || rise<.58f || rise>1.76f || b.lo.y>p.feet.y+.08f ||
           !overlaps(b,reachPoint,.02f,.02f) || !overlaps(b,landing,0,0)) continue;
        // Require two planted feet, not a grazing corner of a railing.
        if(landing.x<b.lo.x+.146f || landing.x>b.hi.x-.146f ||
           landing.z<b.lo.z+.146f || landing.z>b.hi.z-.146f) continue;
        landing.y=b.hi.y;
        // Test the whole headroom column and the translation over the crest.
        if(!fits(w,m,p.feet,standing+rise+.062f))return false;
        for(int k=1;k<=7;++k) {
            auto check=front(1.035f*float(k)/7.f);
            check.y=landing.y;
            if(!fits(w,m,check,standing+.062f))return false;
        }
        const auto& rival=m.players[1-seat];
        if(rival.active && flatDistance(rival.feet,landing)<.86f &&
           rival.feet.y+height(rival)>landing.y && rival.feet.y<landing.y+standing)return false;
        destination=landing;
        return true;
    }
    return false;
}

namespace {
bool climb(const World& w,const Match& m,int seat,Hunter& p) {
    using namespace sim;
    const float t=float(vaultTicks+1-p.vault)/vaultTicks;
    auto ease=[](float u){u=std::clamp(u,0.f,1.f);return u*u*(3-2*u);};
    const float lift=ease(t/.61f),over=ease((t-.58f)/.42f);
    const auto& a=p.vaultFrom;
    const auto& b=p.vaultTo;
    const float crest=.053f*ease(t/.54f)*(1-ease((t-.7f)/.3f));
    Vec3 next{sim::math::lerp(a.x,b.x,over),sim::math::lerp(a.y,b.y,lift)+crest,sim::math::lerp(a.z,b.z,over)};
    // Dynamic cover and a rival can arrive after takeoff. Drop back into
    // regular gravity at the last legal point. Never teleport through them.
    const auto& rival=m.players[1-seat];
    if(!fits(w,m,next,standing) || (rival.active && flatDistance(rival.feet,next)<.78f &&
       rival.feet.y+height(rival)>next.y && rival.feet.y<next.y+standing)) {
        p.vault=0;p.velocity={};p.vaultFrom=p.vaultTo={};
        return false;
    }
    p.velocity={(next.x-p.feet.x)/dt,(next.y-p.feet.y)/dt,(next.z-p.feet.z)/dt};
    p.feet=next;p.splashing=p.crouched=p.aiming=false;
    p.grounded=--p.vault==0;
    if(p.grounded){p.velocity={};p.vaultFrom=p.vaultTo={};}
    return true;
}

void moveBody(const World& w,const Match& m,int seat,Hunter& p) {
    using namespace sim;
    // Share the remaining space equally on the contact normal. Keep all of
    // the motion around the other body, even while tags are disabled. Use
    // the same constraint on a local prediction and a server tick.
    const auto& rival=m.players[1-seat];
    const float rx=rival.feet.x-p.feet.x,rz=rival.feet.z-p.feet.z;
    constexpr float separation=.80f;
    if (rival.active && rx*rx+rz*rz<1.21f &&
        rival.feet.y < p.feet.y+height(p) && p.feet.y < rival.feet.y+height(rival)) {
        const float distance=sim::math::hypot(rx,rz);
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
        const float buffer=w.land?splitZone:0.f;
        if (north(w,seat)) base.hi.z = w.divideZ-buffer;
        else base.lo.z = w.divideZ+buffer;
    }
    slide(w,m,p,true,p.velocity.x*dt,base.lo.x,base.hi.x);
    slide(w,m,p,false,p.velocity.z*dt,base.lo.z,base.hi.z);
    vertical(w,m,p,w.land?w.land->elevation(p.feet.x,p.feet.z):base.hi.y);
}
} // namespace

void forecastRival(const World& w,const Match& m,int seat,Hunter& p,float retention) {
    if(seat<0||seat>1||!p.active||m.phase!=Phase::Hunt)return;
    if(p.vault&&climb(w,m,seat,p))return;
    retention=std::max(0.f,sim::axis(retention));
    p.velocity.x*=retention;
    p.velocity.z*=retention;
    moveBody(w,m,seat,p);
}

float supportOffset(const World& w,const Match& m,Vec3 point) {
    using namespace sim;
    float offset=-.34f;
    if(w.land)offset=std::clamp(w.land->elevation(point.x,point.z)-point.y,-.16f,.26f);
    localSolid(w,m,point,.1f,[&](const Collider& b){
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

    // Bill the previous tick. Every quiet step, including the first and
    // last, is presented with an active charge on client and server.
    if(quietWading(m,p))--p.seals;
    p.crouched = (input.buttons & Crouch) || (p.crouched && !fits(w,m,p.feet,standing));
    const bool live=m.phase==Phase::Hunt||m.wild;
    if(m.wild)conceal(w,m,p,input);
    p.aiming=p.role==Role::Cyborg && ((input.buttons&Focus)||p.pack.scoped) && live;
    if (p.escape) --p.escape;
    if (p.pulse) --p.pulse;
    if(p.burst)--p.burst;
    const bool strike=p.role==Role::Alien && live && (input.buttons&Strike);
    const bool pressed=strike&&!p.strikeHeld;
    p.strikeHeld=strike;
    if(p.swipe)--p.swipe;
    if(p.vault)p.swipe=0;
    if(p.vault && climb(w,m,seat,p))return;
    if(!p.pack.snared && (input.buttons&Jump) && input.forward>.55f && std::abs(input.strafe)<.62f &&
       !(input.buttons&Crouch) && vaultTarget(w,m,seat,p,p.vaultTo)) {
        p.vaultFrom=p.feet;p.vault=vaultTicks;p.swipe=0;
        p.jumpWindow=p.groundWindow=0;
        if(climb(w,m,seat,p))return;
    }
    const bool dodge=dodgeInput(input);
    if(live && !p.pack.snared && p.role==Role::Cyborg && p.grounded && !p.crouched &&
       !p.burst && !p.aiming && dodge && !p.sideHeld)p.burst=sidestepCycle;
    p.sideHeld=dodge;
    const bool burst=sidestepping(p);
    if(burst)p.aiming=false;

    if (live && !p.pack.snared && p.role == Role::Alien && !p.pulse && (input.buttons & Focus))
        p.pulse = veilCycle;
    // Show a free swipe even when there is no target. A legal reach
    // replaces the gesture in the same tick. It never queues a later tag.
    if(p.escape||recovering(p))p.swipe=0;
    else if(pressed && !p.reachAge && !p.swipe && live && !p.pack.cooldown)
        p.swipe=swipeTicks;
    const bool running = !p.crouched && (input.buttons & Sprint);
    const float level=w.land?Island::waterAt(p.feet,m.water):m.water;
    const float waterDepth = std::clamp((level-p.feet.y)/.75f,0.f,1.f);
    const float runSpeed = veiled(p) ? 8.15f : maxSpeed+(m.wild&&p.role==Role::Alien?(m.roster.sail?.72f:.54f):0.f);
    // The boost belongs to the lateral evasion. Turning forward, crouching or
    // releasing early gives up the extra speed without resetting the cooldown.
    const bool evading=burst && dodge && !p.crouched && p.grounded;
    // Mantle's splayed feet hold traction on the flooded apron. Kestrel
    // keeps a safe line from above at the cost of giving up the short route.
    const float drag = (p.role==Role::Alien ? .158f : .42f)*waterDepth;
    const float f = axis(input.forward), s = axis(input.strafe);
    const float length=sim::math::hypot(f,s);
    const float heading=length>.001f?f/length:1.f;
    // A backpedal cannot match a forward sprint. Turning to run is faster,
    // but gives up sight of the other player. Smoothly interpolate strafing.
    const float pace=running?runSpeed:4.25f;
    const float lateral=evading?8.72f:running?5.45f:4.02f;
    const float directional=heading>=0?sim::math::lerp(lateral,pace,heading):
                                         sim::math::lerp(lateral,3.10f,-heading);
    const float creep=!m.wild?2.25f:p.role==Role::Alien?(m.roster.sail?3.61f:3.15f)+(p.pack.hushed()?.48f:0.f):
                      p.pack.hushed()?3.23f:2.25f;
    const float speed=(p.crouched?creep:p.aiming?std::min(directional,3.16f):directional)*(1-drag)*
                      (p.pack.snared?.082f:1.f);
    const float scale = speed/std::max(1.f,length);
    const float dx = scale*(sim::math::sin(p.yaw)*f+sim::math::cos(p.yaw)*s)-p.velocity.x;
    const float dz = scale*(-sim::math::cos(p.yaw)*f+sim::math::sin(p.yaw)*s)-p.velocity.z;
    const float accel = (evading?78.f:p.grounded?43.f:13.f)*dt;
    const float blend = accel/std::max(accel,sim::math::hypot(dx,dz));
    p.velocity.x += blend*dx;
    p.velocity.z += blend*dz;
    // Keep the collision step bounded even when predicting from a corrected velocity.
    const float cap=evading?8.72f:runSpeed;
    const float limit = cap/std::max(cap,sim::math::hypot(p.velocity.x,p.velocity.z));
    p.velocity.x *= limit;
    p.velocity.z *= limit;
    // Remember a press just before landing and permit a late takeoff at a ledge.
    // Clearing both windows at launch prevents an accidental second jump.
    if (p.grounded) p.groundWindow = 5;
    else if (p.groundWindow) --p.groundWindow;
    if(p.pack.snared)p.jumpWindow=0;
    else if (input.buttons & Jump) p.jumpWindow = 7;
    else if (p.jumpWindow) --p.jumpWindow;
    if (p.jumpWindow && p.groundWindow && !p.crouched) {
        p.jumpWindow = p.groundWindow = 0;
        p.velocity.y = 6.45f;
        p.grounded = false;
    }
    moveBody(w,m,seat,p);
    const float surface=w.land?Island::waterAt(p.feet,m.water):m.water;
    p.splashing = p.grounded && running && p.feet.y < surface && !quietWading(m,p) &&
                  sim::math::hypot(p.velocity.x,p.velocity.z) > 1.f;
}
} // namespace undertow
