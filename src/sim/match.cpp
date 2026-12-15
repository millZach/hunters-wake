#include "geometry.hpp"
#include "undertow/field.hpp"

namespace undertow {
using namespace sim;

Match newMatch(const World& w) {
    Match m;
    m.wild=bool(w.land);
    if(w.land) {
        m.water=.23f;
        for(unsigned i=0;i<herdSize;++i) {
            auto& b=m.field.bears[i];b.feet=w.land->dens[i];b.yaw=i*2.399963f;
        }
    }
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
    if(w.land)return craftCheck(w,m,seat,recipes.front(),position)==FieldEvent::None;
    const auto& p = m.players[seat];
    position = {p.feet.x+2.05f*sim::math::sin(p.yaw),p.feet.y,p.feet.z-2.05f*sim::math::cos(p.yaw)};
    if (!p.active || !p.grounded || !p.carrying || p.deployed || p.recalled ||
        (m.phase != Phase::Prepare && m.phase != Phase::Hunt)) return false;
    if(std::abs(position.y-w.beacon.y)<.2f && flatDistance(position,w.beacon)<beaconRadius+1.2f)
        return false;
    Collider box = cover(position);
    const auto base = bounds(w);
    if (box.lo.x < base.lo.x || box.hi.x > base.hi.x ||
        box.lo.z < base.lo.z || box.hi.z > base.hi.z ||
        (m.phase == Phase::Prepare && !homeSide(w,seat,position.z,coverHalf.z))) return false;
    for (const auto& other : m.players)
        if (other.active && overlaps(box,other.feet) &&
            other.feet.y < box.hi.y && other.feet.y+height(other) > box.lo.y) return false;

    bool supported=!w.land && std::abs(position.y-base.hi.y)<eps;
    if(w.land && std::abs(w.land->elevation(position.x,position.z)-p.feet.y)<.72f) {
        position.y=w.land->elevation(position.x,position.z);
        if(position.y>.62f) {
            supported=true;
            for(float x:{-coverHalf.x,coverHalf.x})for(float z:{-coverHalf.z,coverHalf.z})
                supported&=std::abs(w.land->elevation(position.x+x,position.z+z)-position.y)<.29f;
        }
        box=cover(position);
    }
    for (const auto& b : w.solids) {
        if (b.shape == Shape::Solid && std::abs(position.y-b.hi.y) < eps &&
            b.lo.x <= box.lo.x && b.hi.x >= box.hi.x &&
            b.lo.z <= box.lo.z && b.hi.z >= box.hi.z) supported = true;
    }
    bool clear = true;
    localSolid(w,m,position,coverHalf.x,[&](const Collider& b) {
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
    target.y += std::clamp(from.y+range*sim::math::tan(c.pitch)-base.y,.35f,height(a)-.05f);
    const float dx = target.x-from.x, dy = target.y-from.y, dz = target.z-from.z;
    const float dot = (dx*sim::math::sin(c.yaw)-dz*sim::math::cos(c.yaw))*sim::math::cos(c.pitch) +
                      dy*sim::math::sin(c.pitch);
    // Aim at any point along the visible body within a four-degree half cone.
    return dot >= .99756405f*std::sqrt(dx*dx+dy*dy+dz*dz) &&
           lineOfSight(w,m,from,target);
}

int nearbyPickup(const World& w, const Match& m, int seat) {
    if(w.land)return std::max(-1,fieldPickup(w,m,seat));
    if (seat < 0 || seat > 1 || (m.phase!=Phase::Prepare && m.phase!=Phase::Hunt)) return -1;
    const auto& p = m.players[seat];
    if (!p.active || p.carrying || p.spare!=Spare::Unspent || p.vault) return -1;
    float best = reach*reach;
    int id = -1;
    for (int i=0;i<int(w.pickups.size());++i) {
        const auto v = w.pickups[i];
        if(m.phase==Phase::Prepare&&!homeSide(w,seat,v.z,.01f))continue;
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

bool canFitSeals(const World& w,const Match& m,int seat) {
    if(w.land)return false;
    if(seat<0 || seat>1 || (m.phase!=Phase::Prepare && m.phase!=Phase::Hunt))return false;
    const auto& p=m.players[seat];
    if(!p.active || !p.grounded || p.vault || !p.deployed || !hasLure(p) ||
       std::abs(p.feet.y-p.shelter.y)>.38f)return false;
    const float dx=p.feet.x-p.shelter.x,dz=p.feet.z-p.shelter.z;
    const float range=flatDistance(p.feet,p.shelter);
    if(range>2.38f || dz*sim::math::cos(p.yaw)-dx*sim::math::sin(p.yaw)<.64f*range)return false;
    // End the sight ray just outside the first panel it intersects.
    const float edge=std::max(std::abs(dx)/coverHalf.x,std::abs(dz)/coverHalf.z);
    const float t=1.012f/std::max(edge,1.f);
    return lineOfSight(w,m,eyes(p),{p.shelter.x+t*dx,p.shelter.y+1.07f,p.shelter.z+t*dz});
}

namespace {
void interact(const World& w, Match& m, int seat, std::uint16_t buttons) {
    if(w.land){salvage(w,m,seat,buttons);return;}
    auto& p = m.players[seat];
    if(p.lure && !--p.lure)p.lureOrigin={};
    if (buttons & Interact) {
        // A separate press spends the spare. A simultaneous explicit
        // placement retains its original meaning.
        if(!(buttons&Shelter) && canFitSeals(w,m,seat)) {
            p.spare=Spare::Seals;p.seals=sealTicks;p.carrying=false;
            return;
        }
        const int id = nearbyPickup(w,m,seat);
        if (id >= 0) {
            m.pickupOwner[id] = static_cast<std::int8_t>(seat);
            p.carrying = true;
        }
    }
    if((buttons&Shelter) && hasLure(p) && m.phase==Phase::Hunt && p.grounded &&
       !p.escape) {
        p.lureOrigin=p.feet;
        p.lure=lureTicks;p.spare=Spare::Lure;p.carrying=false;
        return;
    }
    Vec3 position;
    if ((buttons & Shelter) && canPlace(w,m,seat,position)) {
        p.shelter = position;
        p.deployed = true;
        p.carrying = false;
    }
}

void finish(Match& m,int winner,Outcome reason) {
    m.outcome=reason;
    m.winner = static_cast<std::int8_t>(winner);
    m.phase = Phase::Result;
    m.remaining = 0;
    if (winner >= 0) ++m.score[winner];
    for (auto& p : m.players) {
        p.velocity = {};
        p.aiming = false;
        p.swipe=0;
        p.splashing = false;
        p.ready = false;
    }
}

void tag(Match& m,int winner) {
    auto& victim=m.players[1-winner];
    if (!victim.deployed || victim.recalled) {
        finish(m,winner,m.players[winner].role==Role::Cyborg?Outcome::Focus:Outcome::Contact);
        return;
    }
    // A shelter is a one-use anchor. Its own volume has already passed the
    // placement, support and overlap tests. Consume it before returning there.
    m.trail={};m.cyborgTrail={};m.sightAge=0;
    if(m.wild) {
        auto& kit=victim.pack;
        kit.health=100;kit.hit=kit.wound=kit.snared=kit.shade=kit.cooldown=0;
        kit.target=-1;kit.scoped=false;
        victim.ready=false;victim.pulse=0;victim.crouched=false;victim.aiming=false;
        report(victim,FieldEvent::Returned);
    }
    victim.deployed=false;
    victim.recalled=true;
    victim.feet=victim.shelter;
    victim.velocity={};
    victim.grounded=true;
    victim.splashing=false;
    victim.escape=escapeWindow;
    victim.jumpWindow=victim.groundWindow=victim.vault=0;
    victim.vaultFrom=victim.vaultTo={};victim.burst=0;
    for(auto& p:m.players) {p.focus=0;p.grace=0;p.reachAge=p.swipe=0;}
}
void reset(const World& w, Match& m, bool rematch) {
    Match next = newMatch(w);
    next.roster=m.roster;
    next.tick = m.tick;
    if (rematch) {
        next.round = m.round+1;
        next.score = m.score;
        next.phase = Phase::Prepare;
        next.remaining = prepareTime(w);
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

void sim::finishWild(Match& m,int victim,bool animal) {
    if(m.phase==Phase::Result)return;
    auto& p=m.players[victim];
    if(animal&&(!p.deployed||p.recalled))finish(m,1-victim,Outcome::Wildlife);
    else tag(m,1-victim);
}
const char* outcomeName(Outcome reason) {
    switch(reason) {
        case Outcome::Contact:return "contact";
        case Outcome::Focus:return "focus";
        case Outcome::Beacon:return "beacon";
        case Outcome::Recall:return "recall";
        case Outcome::Draw:return "timeout";
        case Outcome::Wildlife:return "wildlife";
        default:return "pending";
    }
}

bool onBeacon(const World& w,const Hunter& p) {
    return p.active && p.grounded && !p.escape && std::abs(p.feet.y-w.beacon.y)<.095f &&
           flatDistance(p.feet,w.beacon)<=beaconRadius;
}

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

bool advanceReach(const World& w,const Match& m,Hunter& a,const Hunter& c,bool strike) {
    // A tap commits to one extension. Keeping the control down lets the
    // hunter follow through while closing the last gap.
    if(!strike && (a.reachAge==0 || a.reachAge==reachTicks)) {
        a.reachAge=0;
        return false;
    }
    const auto center=bodyOrigin(c);
    const float distance=flatDistance(center,a.feet);
    const float forward=(center.x-a.feet.x)*sim::math::sin(a.yaw)-(center.z-a.feet.z)*sim::math::cos(a.yaw);
    // Begin the gesture at the end of recovery, but never score during it.
    // Looking away or slipping behind cover costs the whole approach.
    if(m.phase!=Phase::Hunt || a.escape || c.escape || a.vault ||
       a.pulse>=veilCycle-veilDuration-veilRecovery+reachTicks ||
       distance>reachStart || forward<.62f*distance ||
       a.feet.y>=center.y+height(c) || center.y>=a.feet.y+height(a) ||
       !lineOfSight(w,m,above(center,.68f*height(c)),above(a.feet,.71f*height(a)))) {
        a.reachAge=0;
        return false;
    }
    a.swipe=0;
    if(a.reachAge<reachTicks)++a.reachAge;
    return a.reachAge==reachTicks && !recovering(a) && distance<=contactRange;
}

void step(const World& w, Match& m, const std::array<Input, 2>& inputs) {
    m.sightAge=0;
    if(m.phase==Phase::Hunt) {
        const int alien=m.players[0].role==Role::Alien?0:1;
        const auto& mantle=m.players[alien];
        m.trail[m.tick%maxViewAge]={bodyOrigin(mantle),m.tick,mantle.crouched,!veiled(mantle)&&!mantle.escape};
        if(m.wild) {
            const auto& c=m.players[1-alien];
            m.cyborgTrail[m.tick%maxViewAge]={bodyOrigin(c),m.tick,c.crouched,!sidestepping(c)&&!c.escape};
        }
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
        m.remaining = prepareTime(w);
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
    if(w.land){
        wildlife(w,m,inputs);
        if(m.phase==Phase::Result)return;
    }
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
            m.remaining = huntTime(w);
        }
        return;
    }
    m.huntElapsed=huntTime(w)-m.remaining+1;
    if(!m.wild) {
    const int cyborg = m.players[0].role == Role::Cyborg ? 0 : 1;
    auto& c = m.players[cyborg];
    auto& a = m.players[1-cyborg];
    if (advanceReach(w,m,a,c,(inputs[1-cyborg].buttons&Strike)!=0)) {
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
    }
    if(beaconActive(m)) {
        const bool left=onBeacon(w,m.players[0]),right=onBeacon(w,m.players[1]);
        if(left!=right) {
            const int owner=left?0:1;
            if(++m.control[owner]>=beaconGoal) {
                finish(m,owner,Outcome::Beacon);
                return;
            }
        }
    }
    --m.remaining;
    m.water = w.land?.23f+.52f*std::min(1.f,float(m.huntElapsed)/(360*tickRate)):
                      -.25f+std::min(1.f,float(m.huntElapsed)/floodTicks);
    if (!m.remaining) {
        // Tags always win on the final tick. At the bell compare uncontested
        // presence, then prior tags. A true tie never awards a seat by order.
        if(m.control[0]!=m.control[1])finish(m,m.control[0]>m.control[1]?0:1,Outcome::Beacon);
        else if(m.players[0].recalled!=m.players[1].recalled)
            finish(m,m.players[0].recalled?1:0,Outcome::Recall);
        else finish(m,-1,Outcome::Draw);
    }
}
} // namespace undertow
