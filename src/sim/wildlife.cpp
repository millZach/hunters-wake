#include "geometry.hpp"
#include "undertow/field.hpp"

namespace undertow {
using namespace sim;

float rainfall(const Match& m) {
    if(!m.wild)return 1;
    // Match time follows the authoritative clock. A pause, delayed peer
    // or a replay starting on a nonzero server tick sees the same squall.
    unsigned tick=m.phase==Phase::Prepare?islandPrep-std::min<unsigned>(islandPrep,m.remaining):m.huntElapsed;
    float t=(tick%(132*tickRate))/float(132*tickRate);
    float wave=1.f-std::abs(2*t-1.f);
    return .31f+.69f*wave*wave*(3-2*wave);
}
float sightRange(const Match& m,const Hunter& c) {
    if(!m.wild)return focusRange;
    return ((c.pack.scoped?(m.roster.rook?158.f:128.f):54.f)+(c.pack.empowered()?23.f:0.f))*(1.086f-.204f*rainfall(m));
}
float clawReach(const Match& m,const Hunter& a) {
    return m.wild?(m.roster.sail?1.73f:1.98f)+(a.pack.empowered()?.32f:0.f):contactRange;
}
float concealment(const Hunter& p) {return p.role==Role::Alien?float(p.pack.shade)/shadeLimit:0.f;}

void sim::conceal(const World& w,const Match& m,Hunter& p,const Input& in) {
    auto& k=p.pack;
    k.scoped=p.role==Role::Cyborg && (in.buttons&Scope) && !p.escape && !p.vault;
    if(k.eventTime&&!--k.eventTime)k.event=FieldEvent::None;
    if(k.cooldown)--k.cooldown;
    if(k.wound)--k.wound;
    if(k.hit)--k.hit;
    if(k.snared&&!--k.snared)report(p,FieldEvent::Freed);
    // The original cyborg is steadier at distance. Kestrel cycles her
    // lateral evasion faster without changing its travel or animation.
    if(p.role==Role::Cyborg) {
        if(p.burst&&!sidestepping(p)) {
            if(!m.roster.rook&&p.burst%3==1)--p.burst;
            if(k.hushed()&&p.burst>1)--p.burst;
        }
        return;
    }
    if(p.pulse&&!recovering(p)) {
        if(m.roster.sail&&p.pulse%4==2)--p.pulse;
        if(k.hushed()&&p.pulse>1)--p.pulse;
    }
    const bool broken=p.escape||p.vault||k.snared||k.wound>45||k.cooldown||veiled(p)||
                      (in.buttons&(Strike|Focus|Jump|Interact|craftMask));
    if(broken){k.shade=0;return;}
    const float falloff=w.land&&p.crouched&&p.grounded?w.land->canopy(p.feet):0;
    const float motion=math::hypot(p.velocity.x,p.velocity.z);
    const float blend=std::clamp((falloff-.085f)*1.62f,0.f,1.f);
    int goal=int(shadeLimit*blend*(motion<.52f?1.f:m.roster.sail?.95f:.79f));
    // Brineveil carries a gathered colour across a small gap in cover.
    // Starting in the open grants no pigment. Standing still out of cover
    // bleeds it off as well, and the same revealing actions still break it.
    const bool held=k.hushed()&&p.grounded&&p.crouched;
    int next=std::clamp(goal,int(k.shade)-(held?1:5),int(k.shade)+(m.roster.sail?3:2)+(held?2:0));
    k.shade=std::uint8_t(next);
}

namespace {
using E=FieldEvent;
constexpr int rivalId=int(herdSize);
void hurt(Match& m,int id,int value,bool animal) {
    auto& p=m.players[id];auto& k=p.pack;
    if(p.escape||m.phase==Phase::Result||!k.health)return;
    if(k.wound>68&&animal)return;
    if(p.role==Role::Alien&&!m.roster.sail)value=std::max(1,value-3);
    k.health=std::uint8_t(std::max(0,int(k.health)-value));
    k.wound=84;k.shade=0;
    report(p,animal?E::Wildlife:E::Wounded);
    if(!k.health)finishWild(m,id,animal);
}
bool insideRing(Works& ring,Vec3 pos,float range) {
    if(!ring.active||flatDistance(pos,ring.at)>range||std::abs(pos.y-ring.at.y)>.68f)return false;
    ring.active=false;
    return true;
}
void snares(Match& m) {
    for(int owner=0;owner<2;++owner)for(auto& ring:m.field.rings[owner]) {
        if(!ring.active)continue;
        auto& p=m.players[1-owner];
        if(catchInRing(m.phase,ring,p)) {
            report(p,E::Snared);report(m.players[owner],E::Tripped);
            continue;
        }
        for(auto& b:m.field.bears)if(b.health&&!b.bound&&insideRing(ring,b.feet,1.12f)) {
            b.bound=219;b.warn=0;
            report(m.players[owner],E::Tripped);
            break;
        }
    }
}
struct Mark {
    int id{-1};
    float quality{1e8f};
};
// Choose only one visible target. Account for body width and eye height
// at all ranges. The closest projected silhouette wins when two overlap.
Mark acquire(const World& w,const Match& m,int seat,const Input& in) {
    const auto& p=m.players[seat];
    const auto eye=eyes(p);
    const float dx=math::sin(p.yaw),dz=-math::cos(p.yaw),cp=math::cos(p.pitch),sp=math::sin(p.pitch);
    const bool far=p.role==Role::Cyborg;
    const float span=far?sightRange(m,p):clawReach(m,p)+.68f;
    Mark result{};
    auto test=[&](int id,Vec3 pos,float h,float width,float veil) {
        const float r=flatDistance(eye,pos);
        if(r>span||r>span*(1.f-.95f*veil)+2.1f)return;
        const float x=pos.x-eye.x,z=pos.z-eye.z;
        const float forward=x*dx+z*dz;
        if(forward<r*(far?.69f:.46f))return;
        Vec3 point=above(pos,far?std::clamp(eye.y+r*math::tan(p.pitch)-pos.y,.25f,h):h*.64f);
        if(far) {
            const float dy=point.y-eye.y;
            const float across=std::abs(x*dz-z*dx);
            const float off=std::abs(forward*sp-dy*cp);
            const float cone=p.pack.scoped?.0052f:.023f;
            const float tolerance=width+cone*r;
            if(across*across+off*off>tolerance*tolerance)return;
        } else if(p.feet.y>=pos.y+h+.16f || pos.y>p.feet.y+height(p))return;
        if(r>=result.quality||!lineOfSight(w,m,far?eye:above(p.feet,.76f),point))return;
        result={id,r};
    };
    if(m.phase==Phase::Hunt) {
        const auto& q=m.players[1-seat];
        if(!q.escape&&!veiled(q)) {
            auto base=bodyOrigin(q);
            bool low=q.crouched;
            const auto age=m.tick-in.viewTick;
            if(in.viewTick&&age&&age<=maxViewAge) {
                const auto& t=(far?m.trail:m.cyborgTrail)[in.viewTick%maxViewAge];
                // Use only server-recorded poses. For close contact allow a
                // small change in bearing, never a completed dodge or a hit
                // through today's terrain, wall, recall or height change.
                const float gap=flatDistance(eye,base);
                const Vec3 from=far?eye:above(p.feet,.76f);
                const bool near=!far&&!sidestepping(q)&&!q.vault&&
                    gap<=clawReach(m,p)+.19f&&flatDistance(base,t.base)<.69f&&
                    std::abs(base.y-t.base.y)<.39f;
                if(t.tick==in.viewTick&&t.visible&&(far?gap<=span:near)&&
                   lineOfSight(w,m,from,above(base,(far?.67f:.64f)*height(q)))) {
                    base=t.base;low=t.low;
                }
            }
            test(rivalId,base,(low?sim::low:standing)-.059f,.337f,concealment(q));
        }
    }
    for(unsigned i=0;i<herdSize;++i) {
        auto& b=m.field.bears[i];
        if(!b.health||(m.phase==Phase::Prepare&&!homeSide(w,seat,b.feet.z,.1f)))continue;
        test(int(i),b.feet,1.25f,.62f,0);
    }
    return result;
}
void attack(const World& w,Match& m,int seat,const Input& input) {
    auto& p=m.players[seat];auto& k=p.pack;
    const bool longRange=p.role==Role::Cyborg;
    const bool busy=p.escape||p.vault||k.cooldown||recovering(p)||m.phase==Phase::Result;
    const bool active=longRange?bool((input.buttons&Focus)&&p.aiming):
                                bool((input.buttons&Strike)||(p.reachAge>0&&p.reachAge<reachTicks));
    auto clear=[&]{p.focus=0;p.grace=p.reachAge=0;k.target=-1;};
    if(!active||busy){clear();return;}
    Mark target=acquire(w,m,seat,input);
    // Stillwake can keep a partial track through a brief aim correction.
    // Cover, a broken hold and a veil discard it immediately. No progress
    // is earned during the correction, and changing targets starts over.
    if(target.id<0) {
        if(longRange&&k.hushed()&&p.grace&&k.target==rivalId) {
            const auto& q=m.players[1-seat];
            const auto point=bodyOrigin(q);
            if(!q.escape&&!veiled(q)&&flatDistance(p.feet,point)<=sightRange(m,p)&&
               lineOfSight(w,m,eyes(p),above(point,.67f*height(q)))) {
                --p.grace;return;
            }
        }
        clear();return;
    }
    if(k.target!=target.id){clear();k.target=std::int8_t(target.id);}
    if(longRange) {
        // A ray blocked by terrain or a broken track never completes a tag.
        // The prism is strongest at distance. Reduce its tracking rate
        // smoothly inside ten metres without changing its wildlife response.
        const float nearCost=target.id==rivalId?9.f*std::clamp((10.f-target.quality)/7.f,0.f,1.f):0.f;
        const bool still=k.hushed()&&p.crouched&&p.grounded;
        p.grace=k.hushed()?focusGrace:0;
        const float duration=(k.scoped?26.f:34.f)-(still?6.f:k.empowered()?3.f:0.f)+nearCost;
        p.focus=std::min(1.f,p.focus+1.f/duration);
        if(p.focus<1.f-eps)return;
    } else {
        p.swipe=0;
        if(p.reachAge<reachTicks)++p.reachAge;
        if(p.reachAge<reachTicks||target.quality>clawReach(m,p))return;
    }
    clear();
    k.cooldown=std::uint8_t(longRange?(k.hushed()?23:k.empowered()?29:32):m.roster.sail?32:34);
    k.hit=23;k.shade=0;
    report(p,E::Landed);
    if(target.id==rivalId) {
        int value=longRange?(k.scoped?38:37):m.roster.sail?39:46;
        if(k.empowered())value+=longRange?6:10;
        hurt(m,1-seat,value,false);
    } else {
        auto& b=m.field.bears[target.id];
        b.health=std::uint8_t(std::max(0,int(b.health)-(k.empowered()?58:longRange?40:51)));
        b.recoil=14;b.target=std::int8_t(seat);
        if(!b.health){b.warn=b.bound=b.rest=0;b.target=-1;++k.defeated;report(p,E::Defeated);}
    }
}
float turn(float from,float to,float limit) {
    constexpr float pi=3.14159265f;
    float delta=to-from;
    while(delta>pi)delta-=2*pi;
    while(delta<-pi)delta+=2*pi;
    from+=std::clamp(delta,-limit,limit);
    return from>pi?from-2*pi:from<-pi?from+2*pi:from;
}
void beast(const World& w,Match& m,unsigned id) {
    auto& b=m.field.bears[id];
    if(b.recoil)--b.recoil;
    if(!b.health)return;
    if(b.rest)--b.rest;
    if(b.bound){--b.bound;b.warn=0;return;}
    const Vec3 home=w.land->dens[id];
    const bool guard=isGloam(id);
    const auto range=(guard?37.f:27.f)*(1.102f-.23f*rainfall(m));
    auto canSee=[&](const Hunter& p){
        return lineOfSight(w,m,above(b.feet,.92f),above(p.feet,height(p)*.627f));
    };
    if(b.warn) {
        if(!--b.warn) {
            if(b.target>=0) {
                const auto& p=m.players[b.target];
                if(!p.escape&&flatDistance(p.feet,b.feet)<2.27f&&
                   std::abs(p.feet.y-b.feet.y)<1.26f&&canSee(p))hurt(m,b.target,guard?32:24,true);
            }
            b.rest=81;
        }
        return;
    }
    if(b.recoil>8)return;
    // A lure is a real world point. It can lead a guard off a crossing,
    // and moving quietly through woods shortens its notice distance.
    Vec3 goal{};
    float best=1e6f;int tracked=-1;
    for(int i=0;i<2;++i) {
        const auto& p=m.players[i];
        if(m.phase==Phase::Prepare && (!homeSide(w,i,b.feet.z,.2f)||guard))continue;
        if(p.lure && lureBeat(p)>=0 && flatDistance(b.feet,p.lureOrigin)<range+4 &&
           flatDistance(home,p.lureOrigin)<range+18) {
            goal=p.lureOrigin;best=-1;tracked=-2;
        }
        if(p.escape||flatDistance(home,p.feet)>range+21)continue;
        const float d=flatDistance(p.feet,b.feet);
        const float muffled=p.pack.hushed()&&p.role==Role::Cyborg&&!p.splashing?.57f:1.f;
        const float noise=(p.crouched?.42f:p.splashing?1.31f:1.f)*muffled;
        const float detect=std::max(2.4f,range*(b.target==i?1.3f:noise)*(1-.91f*concealment(p)));
        if(d>detect||d>=best||(!canSee(p)&&d>4.f))continue;
        best=d;tracked=i;goal=p.feet;
    }
    b.target=std::int8_t(tracked);
    float pace=guard?4.93f:4.37f;
    if(tracked==-1) {
        // Stagger the loops so two dens never share a patrol beat.
        const float phase=(m.tick%86400)*(.0026f+float(id%3)*.00042f)+id*2.4f;
        const float radius=guard?8.7f:13.2f;
        goal={home.x+radius*math::cos(phase),home.y,home.z+radius*.63f*math::sin(phase*1.86f)};
        pace=1.32f;
        if((m.tick+id*171u)%780<70)return;
    }
    if(b.rest>55)return;
    float wanted=math::atan2(goal.x-b.feet.x,b.feet.z-goal.z);
    const auto distance=flatDistance(goal,b.feet);
    if(tracked>=0&&distance<1.98f&&!b.rest&&std::abs(goal.y-b.feet.y)<1.2f&&canSee(m.players[tracked])) {
        b.yaw=wanted;b.warn=guard?32:40;return;
    }
    if(distance<(tracked<0?.47f:1.09f))return;
    const auto previous=b.yaw;
    auto valid=[&](Vec3& p) {
        if(!w.land->open(p,.48f))return false;
        p.y=w.land->elevation(p.x,p.z);
        if(p.y<-.28f||std::abs(p.y-b.feet.y)>.47f)return false;
        if(m.phase==Phase::Prepare&&guard&&std::abs(p.z-w.divideZ)>splitZone-.72f)return false;
        if(m.phase==Phase::Prepare&&!guard&&!homeSide(w,home.z>0?0:1,p.z,.7f))return false;
        bool free=true;
        localSolid(w,m,p,.48f,[&](const Collider& wall){
            if(overlaps(wall,p,.48f,.48f)&&wall.hi.y>p.y+.19f&&wall.lo.y<p.y+1.17f)free=false;
        });
        if(!free)return false;
        for(auto& other:m.field.bears)if(&other!=&b&&other.health&&flatDistance(other.feet,p)<1.24f&&
            flatDistance(other.feet,p)<flatDistance(other.feet,b.feet))return false;
        return true;
    };
    // Probe a short arc before stepping. Keep the same tangent along an
    // obstacle and avoid turning in place between equally good detours.
    const float side=(id&1u)?1.f:-1.f;
    const float move=std::min(distance,pace*dt);
    for(float offset:{0.f,.49f,-.49f,1.06f,-1.06f,1.61f,-1.61f,2.2f,-2.2f}) {
        float angle=wanted+side*offset;
        float dx=math::sin(angle),dz=-math::cos(angle);
        Vec3 test{b.feet.x+dx*.41f,b.feet.y,b.feet.z+dz*.41f};
        if(!valid(test))continue;
        Vec3 next{b.feet.x+dx*move,b.feet.y,b.feet.z+dz*move};
        if(!valid(next))continue;
        b.feet=next;b.yaw=turn(previous,angle,tracked==-1?.055f:.15f);
        b.stride+=move*(tracked==-1?4.91f:3.76f);
        if(b.stride>6.2831853f)b.stride-=6.2831853f;
        return;
    }
}
} // namespace
bool sim::catchInRing(Phase phase,Works& ring,Hunter& p) {
    if(phase!=Phase::Hunt||p.escape||p.pack.snared||!insideRing(ring,p.feet,.91f))return false;
    p.pack.snared=126;p.pack.shade=0;p.burst=0;p.pulse=0;p.velocity.x=p.velocity.z=0;
    return true;
}
bool canStrikeRival(const World& w,const Match& m,int seat,bool completes) {
    const auto& p=m.players[seat];
    if(!m.wild||p.role!=Role::Alien||m.phase!=Phase::Hunt||p.escape||p.vault||recovering(p)||p.pack.cooldown)return false;
    const auto target=acquire(w,m,seat,{});
    if(target.id!=rivalId)return false;
    return !completes||(p.pack.target==rivalId&&p.reachAge+1>=reachTicks&&target.quality<=clawReach(m,p));
}
void sim::wildlife(const World& w,Match& m,const std::array<Input,2>& in) {
    snares(m);
    const int first=int(m.tick&1);
    attack(w,m,first,in[first]);
    attack(w,m,1-first,in[1-first]);
    for(unsigned i=0;i<herdSize && m.phase!=Phase::Result;++i)beast(w,m,i);
}
} // namespace undertow
