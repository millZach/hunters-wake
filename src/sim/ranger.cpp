#include "undertow/field.hpp"
#include "geometry.hpp"
#include <numbers>
#include <queue>
#include <tuple>

namespace undertow {
namespace {
using namespace sim;
constexpr float pi=std::numbers::pi_v<float>;
constexpr float tau=pi*2;
float bearing(Vec3 a,Vec3 b) {return math::atan2(b.x-a.x,a.z-b.z);}
float direction(float yaw,float ideal,float step) {
    return std::remainder(yaw+std::clamp(std::remainder(ideal-yaw,tau),-step,step),tau);
}
bool freeStep(const World& w,const Match& m,int seat,Vec3& v) {
    if(m.phase==Phase::Prepare&&!homeSide(w,seat,v.z,.39f))return false;
    auto& s=*w.land;
    if(!s.open(v,.42f))return false;
    v.y=s.elevation(v.x,v.z);
    if(std::abs(v.x)<23&&std::abs(v.z+2)<26) {
        // Use either of the two real ramp entrances. The survey under
        // the station (at sea level) cannot stand in for the upper deck.
        const float z=std::abs(v.z-w.beacon.z);
        if(v.x>.36f&&v.x<3.24f&&z<12.26f)
            v.y=3.6f*std::clamp((12.f-z)*.125f,0.f,1.f);
        for(auto& b:w.solids) {
            if(!overlaps(b,v,.376f,.376f)||b.shape==Shape::Ramp)continue;
            if(b.lo.y<v.y+1.81f&&b.hi.y>v.y+.17f)return false;
        }
    }
    for(auto& p:m.players)if(p.deployed&&overlaps(cover(p.shelter),v,.411f,.411f))return false;
    for(auto& row:m.field.walls)for(auto& b:row)if(b.active&&overlaps(cover(b.at),v,.411f,.411f))return false;
    return true;
}
bool straight(const World& w,const Match& m,int seat,Vec3 p,Vec3 q) {
    const int n=1+int(flatDistance(p,q)/.32f);
    for(int i=1;i<=n;++i) {
        const float t=float(i)/n;
        Vec3 at{p.x+t*(q.x-p.x),0,p.z+t*(q.z-p.z)};
        if(!freeStep(w,m,seat,at))return false;
    }
    return true;
}
// Local, bounded A*. A hunter can cross the island without building a
// second full-resolution island, even after a new wall changes the route.
void trail(const World& w,const Match& m,int seat,Vec3 goal,std::vector<Vec3>& out) {
    out.clear();
    const auto p=m.players[seat].feet;
    const float span=flatDistance(p,goal);
    if(span<9&&straight(w,m,seat,p,goal)){out.push_back(goal);return;}
    constexpr int half=39,side=2*half+1,count=side*side,start=count/2;
    struct Node {float cost{1e8f};int prev{-1};std::int8_t state{};};
    std::array<Node,count> nodes{};
    using Entry=std::tuple<float,int>;
    std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> q;
    auto co=[&](int id) {return Vec3{p.x+float(id%side-half),p.y,p.z+float(id/side-half)};};
    auto ok=[&](int id) {
        auto& n=nodes[id];
        if(!n.state){auto pos=co(id);n.state=freeStep(w,m,seat,pos)?1:-1;}
        return n.state>0;
    };
    nodes[start]={0,-1,1};q.emplace(0.f,start);
    int winner=start;float best=span;
    int visited=0;
    while(!q.empty()&&visited<1850) {
        const auto id=std::get<1>(q.top());q.pop();
        auto& here=nodes[id];
        if(here.state==2)continue;
        ++visited;here.state=2;
        const auto pt=co(id);
        const float delta=flatDistance(pt,goal);
        if(delta<best){winner=id;best=delta;}
        if(delta<.72f||flatDistance(p,pt)>34)break;
        for(int dz=-1;dz<=1;++dz)for(int dx=-1;dx<=1;++dx) {
            const int k=id+dx+dz*side;
            const bool diagonal=dx&&dz;
            if(nodes[k].state==2||!ok(k))continue;
            if(diagonal&&(!ok(id+dx)||!ok(id+dz*side)))continue;
            const auto candidate=co(k);
            const auto cost=here.cost+(diagonal?1.414214f:1.f);
            if(cost>=nodes[k].cost||!straight(w,m,seat,pt,candidate))continue;
            nodes[k].prev=id;nodes[k].cost=cost;
            q.emplace(cost+1.26f*flatDistance(candidate,goal),k);
        }
    }
    for(int id=winner;id!=start&&id>=0;id=nodes[id].prev)out.push_back(co(id));
    std::reverse(out.begin(),out.end());
    if(out.empty())out.push_back(goal);
}
} // namespace
Input PracticePilot::range(const World& w,const Match& m,int seat) {
    if(seat<0||seat>1||!w.land)return {};
    const auto& s=*w.land;
    const auto& p=m.players[seat];
    const auto& k=p.pack;
    const auto& rival=m.players[1-seat];
    const bool alien=p.role==Role::Alien;
    if(round!=m.round||last>m.tick||m.phase==Phase::Waiting||!p.active) {
        reset(seed,plan);round=m.round;
        // Keep each role's plan and temperament when a test swaps camps.
        key=seed*982451653u+unsigned(alien)*113u+round*721u;
        key^=key>>15;key*=0x9e3779b9u;key^=key>>16;
        tactic=plan.tactic==Tactic::Auto?Tactic(1+key%4):plan.tactic;
        lastProgress=p.feet;last=m.tick;
    } else if(last==m.tick) {
        // A second render of one snapshot cannot spend another kit item.
        auto held=previous;
        held.buttons&=~onceMask;
        return held;
    }
    const auto lapse=std::clamp(m.tick-last,1u,6u);
    last=m.tick;
    const bool easy=plan.difficulty==Difficulty::Relaxed;
    const bool hard=plan.difficulty==Difficulty::Veteran;
    const float side=seat?-1.f:1.f;
    Input cmd{p.ack+1,0,0,p.yaw,p.pitch*.85f,0};
    auto done=[&](const char* activity) {
        intent=activity;previous=cmd;
        return cmd;
    };
    if(m.phase==Phase::Waiting)return done("arrival");
    if(m.phase==Phase::Result){cmd.buttons=Ready;return done("return");}
    if(k.health<=63&&k.goods[1]>=2&&!k.wound&&!k.snared&&p.grounded)cmd.buttons|=Mend;
    auto face=[&](Vec3 target,bool aim=false) {
        const float rate=(easy?.056f:hard?.124f:.085f)*float(lapse);
        cmd.yaw=direction(p.yaw,bearing(p.feet,target),rate);
        const float pitch=math::atan2(target.y-eyes(p).y,std::max(.12f,flatDistance(p.feet,target)));
        cmd.pitch=direction(p.pitch,aim?pitch:std::clamp(pitch,-.27f,.23f),rate*.81f);
    };
    auto walk=[&](Vec3 to,bool fast=true) {
        if(flatDistance(p.feet,to)<.68f)return;
        if(m.tick>=nextPlan || flatDistance(goal,to)>2.5f || next>=path.size()) {
            goal=to;trail(w,m,seat,to,path);next=0;nextPlan=m.tick+173;
        }
        while(next+1<path.size()&&flatDistance(path[next],p.feet)<.82f)++next;
        if(next>=path.size())return;
        if(m.tick>=nextScan) {
            for(auto j=std::min(path.size()-1,next+8);j>next;--j)
                if(straight(w,m,seat,p.feet,path[j])){next=j;break;}
            nextScan=m.tick+8;
        }
        auto target=path[next];target.y=s.elevation(target.x,target.z)+1.44f;
        face(target);
        float a=bearing(p.feet,target)-cmd.yaw;
        cmd.forward=math::cos(a);cmd.strafe=math::sin(a);
        const bool running=fast&&flatDistance(p.feet,to)>3.16f;
        if(running&&cmd.forward>.51f)cmd.buttons|=Sprint;
        if(m.tick>=notice) {
            if(flatDistance(p.feet,lastProgress)<.68f) {
                ++failures;
                nextPlan=0;
                if(failures>=2&&!k.snared) {
                    cmd.buttons|=Jump;concealUntil=m.tick+22;
                }
            } else failures=0;
            lastProgress=p.feet;
            notice=m.tick+44;
        }
        if(m.tick<concealUntil) {
            cmd.forward=.29f;cmd.strafe=failures%2?1.f:-1.f;cmd.buttons&=~Sprint;
        }
    };
    if(!plan.fullPrep&&p.deployed&&rival.deployed&&m.phase==Phase::Prepare&&!p.ready&&k.harvests>=6 &&
       (rival.ready||m.remaining<unsigned(islandPrep-52*tickRate)))cmd.buttons|=Ready;
    const auto feet=p.feet;
    const float other=flatDistance(feet,rival.feet);
    const auto sight=above(bodyOrigin(rival),height(rival)*.66f);
    const float arcToRival=std::abs(std::remainder(bearing(feet,sight)-p.yaw,tau));
    // Both hunters can hear the start of a track, but a warning alone
    // conveys neither a position nor the hidden rival's aim.
    const bool tracked=alien&&focusWarning(m,rival)>0;
    if(tracked&&!warningSince)warningSince=m.tick;
    if(!tracked)warningSince=0;
    const bool alarm=warningSince&&m.tick-warningSince>=(hard?13u:easy?28u:21u)+(key^warningSince)%14u;
    if(alarm&&!p.pulse&&!k.snared)cmd.buttons|=Focus;
    const bool sees=m.phase==Phase::Hunt&&!rival.escape&&!veiled(rival)&&
        (arcToRival<1.57f||other<4.8f||seenTicks>0)&&
        other<(alien?64.f:m.roster.rook?152.f:124.f)*(1.086f-.204f*rainfall(m))*(1.f-.95f*concealment(rival))+1.5f &&
        lineOfSight(w,m,eyes(p),sight);
    // Pursue the last seen location. Neither the planner nor the aim
    // routine uses a current rival position after sight has been lost.
    if(sees) {
        memory=sight;stimulus=m.tick;seenTicks+=lapse;
    } else {
        seenTicks=0;
        const bool noisy=rival.splashing||math::hypot(rival.velocity.x,rival.velocity.z)>5.3f;
        const bool muffled=rival.role==Role::Cyborg&&rival.pack.hushed();
        if(m.phase==Phase::Hunt&&noisy&&other<(rival.splashing?23.f:muffled?7.f:15.f)&&!rival.escape) {
            memory=rival.feet;stimulus=m.tick;
        } else if(m.phase==Phase::Hunt&&lureBeat(rival)>=0&&flatDistance(rival.lureOrigin,feet)<24.f) {
            memory=rival.lureOrigin;stimulus=m.tick;
        }
    }
    const Shorebear* beast=nullptr;
    float nearest=alien?13.f:28.f;
    for(const auto& b:m.field.bears) {
        if(!b.health||(m.phase==Phase::Prepare&&!homeSide(w,seat,b.feet.z,.89f)))continue;
        const auto d=flatDistance(feet,b.feet);
        if(d<nearest&&lineOfSight(w,m,eyes(p),above(b.feet,.86f))) {
            beast=&b;nearest=d;
        }
    }
    const bool duel=sees&&(!beast||other<nearest+5.f||nearest>9);
    if((beast||duel)&&!p.escape) {
        const auto target=duel?sight:above(beast->feet,.83f);
        const float gap=duel?other:nearest;
        const bool alert=!duel||seenTicks>(hard?5u:easy?27u:14u);
        if(alien) {
            if(gap>3.6f)walk(target);
            else {
                face(target,true);
                if(gap>clawReach(m,p)-.36f)cmd.forward=1;
                if(!duel&&beast->warn&&beast->warn<21&&beast->warn>4)cmd.forward=-1;
            }
            float arc=std::abs(std::remainder(bearing(feet,target)-cmd.yaw,tau));
            if(arc<1.02f&&alert&&gap<clawReach(m,p)+.63f)cmd.buttons|=Strike;
            if(duel&&!p.pulse&&gap>7&&gap<21&&alert&&(!k.hushed()||k.shade<56||tracked))
                cmd.buttons|=Focus;
            else if(duel&&gap>(k.hushed()?10.f:16.f)&&!recovering(p)&&!k.wound&&
                    (s.canopy(feet)>.56f||(k.hushed()&&k.shade>25))&&(k.hushed()||tactic!=Tactic::Rush))
                cmd.buttons|=Crouch;
        } else {
            face(target,true);
            if(gap<7.f)cmd.forward=-.71f;
            if(duel&&gap<4.f&&!p.burst&&alert&&seenTicks>23&&p.focus<.57f) {
                cmd.buttons|=Sprint;cmd.strafe=(key&1)?1.f:-1.f;cmd.forward=0;
            } else if(alert) {
                if(gap>13||!duel)cmd.buttons|=Scope;
                if(duel&&k.hushed()&&!sidestepping(p))cmd.buttons|=Crouch;
                if(duel) {
                    const float jitter=hard?.0036f:easy?.015f:.0081f;
                    const float fatigue=.42f+.58f*math::cos(float(m.tick%8192)*.025f);
                    cmd.yaw+=jitter*fatigue*math::sin(float(m.tick%8192)*.081f+float((key>>15)&7u));
                    // Reposition when a rail or a trunk defeats an otherwise
                    // plausible track, rather than waiting out the whole hunt.
                    if(seenTicks>253&&k.hit==0&&k.cooldown==0&&p.focus<.18f) {
                        cmd.strafe=key&1?1.f:-1.f;cmd.forward=.45f;
                    }
                }
                cmd.buttons|=Focus;
            }
        }
        return done(duel?(alien?"close":"track"):"shorebear");
    }
    const bool start=m.phase==Phase::Prepare;
    auto offCooldown=m.tick>=buildAttempt;
    auto craft=[&](int index) {
        Vec3 v{};
        if((cmd.buttons&craftMask)||!offCooldown||craftCheck(w,m,seat,recipes[index],v)!=FieldEvent::None)return false;
        cmd.buttons|=recipes[index].action;buildAttempt=m.tick+16;
        return true;
    };
    if(!p.deployed&&!p.recalled&&k.goods[0]>=2&&k.goods[1]>=1) {
        if(craft(0))return done("shelter");
    }
    // A recall consumes the original workbench. A hunter carrying glass
    // still has to move the last few metres back to the starting camp.
    const auto home=w.spawns[seat].feet;
    const bool upgrade=!start&&plan.bond!=BondPlan::None&&!k.bonded()&&k.goods[1]>=2&&k.goods[2]>=2;
    if(upgrade) {
        const bool adaptive=(tactic==Tactic::Stalk||tactic==Tactic::Ambush)&&!(key&64u)&&!p.recalled;
        const bool quiet=plan.bond==BondPlan::Shroud||(plan.bond==BondPlan::Auto&&adaptive);
        if(craft(quiet?6:5))return done(quiet?"shroud":"bond");
        if(p.escape||flatDistance(feet,home)<19.f) {
            walk(home,false);
            return done("resupply");
        }
    }
    if(m.tick>=nextDecision&&fieldPickup(w,m,seat)>=0) {
        cmd.buttons|=Interact;nextDecision=m.tick+7;
    }
    if(start&&k.harvests<6&&flatDistance(feet,w.spawns[seat].feet)<18.f) {
        float best=1e4f;Vec3 target{};
        for(unsigned j=unsigned(seat)*6;j<unsigned(seat+1)*6;++j) {
            if(m.field.collected(j))continue;
            auto a=s.caches[j].feet;const auto d=flatDistance(a,feet);
            if(d<best){best=d;target=a;}
        }
        if(best<100) {
            if(best>1.85f)walk(target,false);else face(target);
            return done("gather");
        }
    }
    if(start&&p.deployed&&k.goods[0]>=2&&k.harvests>=6&&!m.field.walls[seat][0].active&&
       flatDistance(feet,p.shelter)<13.f&&craft(1))return done("fortify");
    if(!start&&stimulus&&m.tick-stimulus<690&&flatDistance(memory,feet)>1.29f) {
        walk(memory);
        return done("search");
    }
    // Both starting camps are self-sufficient. Search the wooded edge
    // before the bell and rotate across the guarded glass bank afterwards.
    if(start) {
        const float route=tactic==Tactic::Flank?45.f:tactic==Tactic::Ambush?-27.f:
                          tactic==Tactic::Stalk?22.f:6.f;
        const Vec3 staging{route+float(int((key>>8)%21)-10),0,w.divideZ+side*(splitZone+8.f)};
        if(flatDistance(feet,staging)>4.f) {
            walk(staging);
            if(!p.deployed&&!p.recalled&&offCooldown&&k.goods[0]>=2&&k.goods[1]) {
                if(!p.pack.wound&&m.tick%25==0)cmd.yaw+=.78f;
            }
            return done("approach");
        }
        face(above(w.beacon,1.4f));if(alien)cmd.buttons|=Crouch;
        return done("watch");
    }
    if(k.goods[0]>=1&&k.goods[1]>=1&&!m.field.rings[seat][0].active&&
       std::abs(feet.z-w.divideZ)<38&&craft(2))return done("snare");
    if(m.remaining<=beaconTicks+25*tickRate) {
        if(onBeacon(w,p)){face(above({1.8f,2.f,w.divideZ-side*10.f},1.2f));return done("beacon");}
        const auto dir=feet.z>w.divideZ?1.f:-1.f;
        auto target=w.beacon;
        if(std::abs(feet.x-w.beacon.x)>1.31f&&feet.y<3.1f)target.z+=dir*14.4f;
        walk(target);
        return done("beacon");
    }
    // Some hunters bank their find, others contest the crossing. Stop
    // the return trip when the beacon becomes the last objective.
    if(upgrade&&(tactic==Tactic::Stalk||tactic==Tactic::Flank)) {
        walk(home);
        return done("return with glass");
    }
    if(k.goods[2]<2&&!k.bonded()&&m.huntElapsed<83*tickRate) {
        float best=1e5f;Vec3 target{};
        for(unsigned j=cacheCount-20;j<cacheCount;++j) {
            if(m.field.collected(j))continue;
            auto pos=s.caches[j].feet;
            float cost=flatDistance(pos,feet)+.16f*std::abs(pos.x-30);
            if(cost<best){best=cost;target=pos;}
        }
        if(best<180.f) {walk(target);return done("tideglass");}
    }
    // A sighting takes priority over this route, which uses known public
    // landmarks. Check the other camp in a quiet match, then the river.
    const auto away=w.spawns[1-seat].feet;
    const std::array<Vec3,6> tour{{{32,0,2},{9,0,-22.f*side},{-31.f*side,0,-139.f*side},
        away,{29.f*side,0,-91.f*side},{-18.f,0,31.f*side}}};
    if(!began)began=m.tick;
    if(flatDistance(feet,tour[leg%6])<3.6f||m.tick-began>90*tickRate) {
        ++leg;began=m.tick;
    }
    walk(tour[leg%6]);
    return done("patrol");
}
} // namespace undertow
