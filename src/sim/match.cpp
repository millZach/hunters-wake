#include "geometry.hpp"

namespace undertow {
using namespace sim;

Match newMatch(const World& w) {
    Match m;
    for (int i = 0; i < 2; ++i) {
        auto& p = m.players[i];
        p.role = i == 0 ? Role::Cyborg : Role::Alien;
        p.feet = w.spawns[i].feet;
        p.yaw = w.spawns[i].yaw;
        p.grounded = true;
    }
    return m;
}

bool canPlace(const World& w, const Match& m, int seat, Vec3& position) {
    if (seat < 0 || seat > 1) return false;
    const auto& p = m.players[seat];
    position = {p.feet.x+2.05f*std::sin(p.yaw),p.feet.y,p.feet.z-2.05f*std::cos(p.yaw)};
    if (!p.active || !p.grounded || !p.carrying || p.deployed ||
        (m.phase != Phase::Prepare && m.phase != Phase::Hunt)) return false;
    const Collider box = cover(position);
    const auto base = bounds(w);
    if (box.lo.x < base.lo.x || box.hi.x > base.hi.x ||
        box.lo.z < base.lo.z || box.hi.z > base.hi.z ||
        (m.phase == Phase::Prepare && !homeSide(w,seat,position.z,coverHalf.z))) return false;
    for (const auto& other : m.players)
        if (other.active && overlaps(box,other.feet) &&
            other.feet.y < box.hi.y && other.feet.y+height(other) > box.lo.y) return false;

    bool supported = std::abs(position.y-base.hi.y) < eps;
    for (const auto& b : w.solids) {
        if (b.shape == Shape::Solid && std::abs(position.y-b.hi.y) < eps &&
            b.lo.x <= box.lo.x && b.hi.x >= box.hi.x &&
            b.lo.z <= box.lo.z && b.hi.z >= box.hi.z) supported = true;
    }
    bool clear = true;
    eachSolid(w,m,[&](const Collider& b) {
        if (overlaps(b,position,coverHalf.x,coverHalf.z) && b.hi.y > box.lo.y+eps &&
            b.lo.y < box.hi.y-eps) clear = false;
    });
    return supported && clear && lineOfSight(w,m,eyes(p),above(position,.8f));
}

bool sim::focused(const World& w, const Match& m, const Hunter& c, const Hunter& a) {
    const Vec3 from = eyes(c);
    const Vec3 base=bodyOrigin(a);
    const float range = flatDistance(from,base);
    if (range > focusRange || veiled(a)) return false;
    Vec3 target = base;
    target.y += std::clamp(from.y+range*std::tan(c.pitch)-base.y,.35f,height(a)-.05f);
    const float dx = target.x-from.x, dy = target.y-from.y, dz = target.z-from.z;
    const float dot = (dx*std::sin(c.yaw)-dz*std::cos(c.yaw))*std::cos(c.pitch) +
                      dy*std::sin(c.pitch);
    // Aim at any point along the visible body within a four-degree half cone.
    return dot >= .99756405f*std::sqrt(dx*dx+dy*dy+dz*dz) &&
           lineOfSight(w,m,from,target);
}

int nearbyPickup(const World& w, const Match& m, int seat) {
    if (seat < 0 || seat > 1 || (m.phase!=Phase::Prepare && m.phase!=Phase::Hunt)) return -1;
    const auto& p = m.players[seat];
    if (!p.active || p.carrying || p.deployed || p.recalled) return -1;
    float best = reach*reach;
    int id = -1;
    for (int i = 0; i < 3; ++i) {
        const auto v = w.pickups[i];
        if (m.pickupOwner[i] != -1) continue;
        const float dx = p.feet.x-v.x, dy = p.feet.y-v.y, dz = p.feet.z-v.z;
        const float d = dx*dx+dy*dy+dz*dz;
        if (d <= best && lineOfSight(w,m,eyes(p),above(v,.3f))) {
            best = d;
            id = i;
        }
    }
    return id;
}

namespace {
void interact(const World& w, Match& m, int seat, std::uint16_t buttons) {
    auto& p = m.players[seat];
    if (buttons & Interact) {
        const int id = nearbyPickup(w,m,seat);
        if (id >= 0) {
            m.pickupOwner[id] = static_cast<std::int8_t>(seat);
            p.carrying = true;
        }
    }
    Vec3 position;
    if ((buttons & Shelter) && canPlace(w,m,seat,position)) {
        p.shelter = position;
        p.deployed = true;
        p.carrying = false;
    }
}

void finish(Match& m, int winner) {
    m.winner = static_cast<std::int8_t>(winner);
    m.phase = Phase::Result;
    m.remaining = 0;
    if (winner >= 0) ++m.score[winner];
    for (auto& p : m.players) {
        p.velocity = {};
        p.aiming = false;
        p.splashing = false;
        p.ready = false;
    }
}

void tag(Match& m,int winner) {
    auto& victim=m.players[1-winner];
    if (!victim.deployed || victim.recalled) {
        finish(m,winner);
        return;
    }
    // A shelter is a one-use anchor. Its own volume has already passed the
    // placement, support and overlap tests. Consume it before returning there.
    m.trail={};m.sightAge=0;
    victim.deployed=false;
    victim.recalled=true;
    victim.feet=victim.shelter;
    victim.velocity={};
    victim.grounded=true;
    victim.splashing=false;
    victim.escape=escapeWindow;
    victim.jumpWindow=victim.groundWindow=victim.vault=0;
    victim.vaultFrom=victim.vaultTo={};victim.burst=0;
    for(auto& p:m.players) {p.focus=0;p.grace=0;}
}
void reset(const World& w, Match& m, bool rematch) {
    Match next = newMatch(w);
    next.tick = m.tick;
    if (rematch) {
        next.round = m.round+1;
        next.score = m.score;
        next.phase = Phase::Prepare;
        next.remaining = prepTicks;
    }
    for (int i = 0; i < 2; ++i) {
        auto& p = next.players[i];
        p.active = m.players[i].active;
        p.ack = m.players[i].ack;
        if (rematch) p.role = m.players[1-i].role;
    }
    m = next;
}
} // namespace

// Test a single historical pose, with the local hunter at the predicted
// location. Present cover, range, recall and veil always take precedence.
static bool tracking(const World& w,Match& m,const Hunter& c,const Hunter& a,const Input& input) {
    if(a.escape||c.escape||veiled(a)||!c.aiming||!(input.buttons&Focus))return false;
    const auto age=m.tick-input.viewTick;
    if(!input.viewTick || !age || age>maxViewAge)return focused(w,m,c,a);
    const auto& sight=m.trail[input.viewTick%maxViewAge];
    if(sight.tick!=input.viewTick)return focused(w,m,c,a);
    if(!sight.visible || flatDistance(c.feet,bodyOrigin(a))>focusRange ||
       !lineOfSight(w,m,eyes(c),above(bodyOrigin(a),height(a)*.68f)))return false;
    Hunter target=a;
    target.feet=sight.base;target.vault=0;target.crouched=sight.low;
    m.sightAge=std::uint8_t(age);
    return focused(w,m,c,target);
}

bool contactEligible(const World& w,const Match& m,const Hunter& a,const Hunter& c) {
    const auto center=bodyOrigin(c);
    return m.phase==Phase::Hunt && !a.escape && !c.escape && !recovering(a) && !a.vault &&
           flatDistance(center,a.feet)<=1.05f && a.feet.y<center.y+height(c) &&
           center.y<a.feet.y+height(a) &&
           lineOfSight(w,m,above(center,.5f*height(c)),above(a.feet,.5f*height(a)));
}

void step(const World& w, Match& m, const std::array<Input, 2>& inputs) {
    m.sightAge=0;
    if(m.phase==Phase::Hunt) {
        const auto& mantle=m.players[m.players[0].role==Role::Alien?0:1];
        m.trail[m.tick%maxViewAge]={bodyOrigin(mantle),m.tick,mantle.crouched,!veiled(mantle)&&!mantle.escape};
    }
    ++m.tick;
    for (int i = 0; i < 2; ++i) {
        auto& p = m.players[i];
        if (p.active && static_cast<std::int32_t>(inputs[i].seq-p.ack) > 0)
            p.ack = inputs[i].seq;
    }
    if (!m.players[0].active || !m.players[1].active) {
        if (m.phase != Phase::Waiting) reset(w,m,false);
        return;
    }
    if (m.phase == Phase::Waiting) {
        m.phase = Phase::Prepare;
        m.remaining = prepTicks;
    }
    if (m.phase == Phase::Result) {
        for (int i = 0; i < 2; ++i)
            if (inputs[i].buttons & Ready) m.players[i].ready = true;
        if (m.players[0].ready && m.players[1].ready) reset(w,m,true);
        return;
    }
    // Use the same starting positions for both contact constraints.
    const Match before=m;
    for (int i = 0; i < 2; ++i) predict(w,before,i,m.players[i],inputs[i]);
    // Alternate priority on simultaneous attempts to collect the same item.
    const int first = static_cast<int>(m.tick & 1u);
    interact(w,m,first,inputs[first].buttons);
    interact(w,m,1-first,inputs[1-first].buttons);
    if (m.phase == Phase::Prepare) {
        const bool equipped=m.players[0].deployed && m.players[1].deployed;
        bool agreed=true;
        for(int i=0;i<2;++i) {
            auto& p=m.players[i];
            if(equipped && (inputs[i].buttons & Ready))p.ready=true;
            agreed=agreed && p.ready;
        }
        if (--m.remaining == 0 || agreed) {
            for(auto& p:m.players)p.ready=false;
            m.phase = Phase::Hunt;
            m.remaining = huntTicks;
        }
        return;
    }
    m.huntElapsed=huntTicks-m.remaining+1;
    const int cyborg = m.players[0].role == Role::Cyborg ? 0 : 1;
    auto& c = m.players[cyborg];
    const auto& a = m.players[1-cyborg];
    if (contactEligible(w,m,a,c)) {
        tag(m,1-cyborg);
        if(m.phase==Phase::Result)return;
    }
    const bool locked=tracking(w,m,c,a,inputs[cyborg]);
    if (locked) {
        c.focus = std::min(1.f,c.focus+1.f/focusDuration);
        c.grace = focusGrace;
    } else if (c.aiming && c.grace && (inputs[cyborg].buttons & Focus) && !veiled(a) &&
               flatDistance(c.feet,bodyOrigin(a)) <= focusRange &&
               lineOfSight(w,m,eyes(c),above(bodyOrigin(a),height(a)*.68f))) {
        // A few frames of aim jitter do not cost an entire track. Hard cover,
        // dropping the input and a mantle pulse still sever it immediately.
        --c.grace;
    } else {
        c.focus = 0;
        c.grace = 0;
    }
    if (c.focus >= 1.f-eps) {
        c.focus = 1.f;
        tag(m,cyborg);
        if(m.phase==Phase::Result)return;
    }
    --m.remaining;
    m.water = -.25f+std::min(1.f,(huntTicks-m.remaining)/(40.f*tickRate));
    if (m.remaining == 0) finish(m,-1);
}
} // namespace undertow
