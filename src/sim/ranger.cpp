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
Vec3 approach(Vec3 start,Vec3 to) {
    // The bridge has a single entrance. A local path search starting
    // outside the cliffs must aim at that entrance. Use the same
    // portal when returning to shore.
    const auto inHall=[](Vec3 a) {
        return a.x< -19.48f&&a.x> -54&&a.z>4.47f&&a.z<10.71f&&a.y>-.15f;
    };
    const Vec3 gate{-18.26f,-.14f,6.6f};
    if(inHall(to)!=inHall(start)&&flatDistance(start,gate)>1.41f)to=gate;
    return to;
}
} // namespace
bool islandFooting(const World& w,const Match& m,int seat,Vec3& point) {
    if(!w.land||seat<0||seat>1)return false;
    point.y=w.land->elevation(point.x,point.z);
    return freeStep(w,m,seat,point);
}
Trail islandTrail(const World& w,const Match& m,int seat,Vec3 destination) {
    Trail result{};
    if(!w.land||seat<0||seat>1)return result;
    if(m.phase==Phase::Prepare&&!sim::homeSide(w,seat,destination.z,.39f)) {
        result.restricted=true;
        return result;
    }
    // Query on the current snapshot without touching either pilot's
    // steering, random state, memory or cached route. Never advertise the
    // fallback heading used by a stuck pilot as a clear path.
    auto from=m.players[seat].feet;
    destination.y=w.land->elevation(destination.x,destination.z);
    auto target=approach(from,destination);
    std::vector<Vec3> path;
    trail(w,m,seat,target,path);
    if(!path.empty() && sim::flatDistance(path.back(),target)<1.5f &&
       sim::flatDistance(path.back(),target)>.001f)path.push_back(target);
    for(std::size_t i=0;i<path.size();) {
        std::size_t end=std::min(i+9,path.size());
        while(end>i && (sim::flatDistance(from,path[end-1])>12.f ||
                         !straight(w,m,seat,from,path[end-1])))--end;
        if(end==i)break;
        i=end;
        auto next=path[i-1];
        if(!islandFooting(w,m,seat,next))break;
        if(sim::flatDistance(from,next)<.001f)continue;
        result.points.push_back(next);
        from=next;
    }
    return result;
}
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
        // A rushing alien blends on the last wooded stretch. It takes
        // deeper cover to slow this approach than a stalking one.
        if(alien&&m.phase==Phase::Hunt&&m.remaining>beaconTicks&&
           !recovering(p)&&!p.escape&&!k.cooldown&&!k.snared&&!k.wound&&
           (cmd.buttons&Sprint)&&!(cmd.buttons&(Interact|craftMask|Jump|Strike|Focus))&&
           !seenTicks&&std::abs(p.feet.z-w.divideZ)<(tactic==Tactic::Rush?63.f:122.f)&&
           (s.canopy(p.feet)>(tactic==Tactic::Rush?.72f:.58f)||(k.hushed()&&k.shade>34))) {
            cmd.buttons=(cmd.buttons&~Sprint)|Crouch;
        }
        // A turn while running to a waypoint must not spend the dodge.
        if(!alien&&!p.burst&&!dodgeSide&&dodgeInput(cmd))cmd.buttons&=~Sprint;
        intent=activity;previous=cmd;
        return cmd;
    };
    if(m.phase==Phase::Waiting)return done("arrival");
    if(m.phase==Phase::Result){cmd.buttons=Ready;return done("return");}
    // A delayed snapshot can report the same wound for several decisions.
    // Wait for inventory feedback before spending another two fibre.
    if(k.health<=63&&k.goods[1]>=2&&!k.wound&&!k.snared&&p.grounded&&m.tick>=buildUntil) {
        cmd.buttons|=Mend;
        buildUntil=m.tick+26;
    }
    auto face=[&](Vec3 target,bool aim=false) {
        const float rate=(easy?.056f:hard?.124f:.085f)*float(lapse);
        cmd.yaw=direction(p.yaw,bearing(p.feet,target),rate);
        const float pitch=math::atan2(target.y-eyes(p).y,std::max(.12f,flatDistance(p.feet,target)));
        cmd.pitch=direction(p.pitch,aim?pitch:std::clamp(pitch,-.27f,.23f),rate*.81f);
    };
    auto walk=[&](Vec3 to,bool fast=true) {
        to=approach(p.feet,to);
        const auto here=p.feet;
        const bool station=here.x> -13.4f&&here.x<17.2f&&std::abs(here.z-w.beacon.z)<16.7f;
        if(station!=hasSearch){nextPlan=0;hasSearch=station;path.clear();next=0;}
        if(station) {
            // Use both walkable floors here. A position under the receiver
            // has exactly the same XZ as a position on the beacon.
            turnTicks=lapse;
            steer(w,m,seat,cmd,to,fast);
            return;
        }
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
    const auto readyAt=tickRate*(46u+(key>>13)%7u);
    const bool offer=plan.readiness==Readiness::Offer&&m.remaining<islandPrep-readyAt;
    if(plan.readiness!=Readiness::FullTime&&m.phase==Phase::Prepare&&!p.ready&&
       p.deployed&&rival.deployed&&k.harvests>=6&&(rival.ready||offer))cmd.buttons|=Ready;
    const auto feet=p.feet;
    const float other=flatDistance(feet,rival.feet);
    const auto sight=above(bodyOrigin(rival),height(rival)*.66f);
    const float arcToRival=std::abs(std::remainder(bearing(feet,sight)-p.yaw,tau));
    // Both hunters can hear the start of a track, but a warning alone
    // conveys neither a position nor the hidden rival's aim.
    const bool tracked=alien&&focusWarning(m,rival)>0;
    if(tracked&&!warningSince)warningSince=m.tick;
    if(!tracked)warningSince=0;
    const bool alarm=warningSince&&m.tick-warningSince>=(hard?10u:easy?25u:14u)+(key^warningSince)%9u;
    // Crossing the forest at a run gives a much poorer look at movement in
    // distant foliage than a steady scan. Keep a sighting while tracking.
    const bool scanning=k.scoped||seenTicks||math::hypot(p.velocity.x,p.velocity.z)<3.8f;
    const float look=alien?87.f:scanning?(m.roster.rook?152.f:124.f):(m.roster.rook?112.f:94.f);
    const bool sees=m.phase==Phase::Hunt&&!rival.escape&&!veiled(rival)&&
        (arcToRival<1.57f||other<4.8f||seenTicks>0)&&
        other<look*(1.086f-.204f*rainfall(m))*(1.f-.95f*concealment(rival))+1.5f &&
        lineOfSight(w,m,eyes(p),sight);
    // Pursue the last seen location. Neither the planner nor the aim
    // routine uses a current rival position after sight has been lost.
    const unsigned reaction=hard?5u:easy?27u:14u;
    if(sees) {
        memory=bodyOrigin(rival);stimulus=m.tick;seenTicks+=lapse;
        recognition=std::min(recognition+lapse,reaction+8);
    } else {
        // A passing branch interrupts the view immediately. Retain only
        // a little reaction time, never the hidden hunter's current pose.
        recognition-=std::min(recognition,lapse);
        seenTicks=0;
        // Listen for separated footfalls. A step and an echo give the
        // same imprecise patch of ground, never a continuous hidden pose.
        if(m.phase==Phase::Hunt&&(!stimulus||m.tick-stimulus>=12)) {
            const bool noisy=rival.splashing||math::hypot(rival.velocity.x,rival.velocity.z)>5.3f;
            const bool muffled=rival.role==Role::Cyborg&&rival.pack.hushed();
            auto hear=[&](Vec3 at) {
                memory={2*std::round(at.x*.5f),std::round(at.y),2*std::round(at.z*.5f)};
                stimulus=m.tick;
            };
            if(noisy&&rival.grounded&&!rival.escape&&other<(rival.splashing?23.f:muffled?7.f:15.f))
                hear(rival.feet);
            else if(lureBeat(rival)>=0&&flatDistance(rival.lureOrigin,feet)<24.f)
                hear(rival.lureOrigin);
        }
    }
    // The motor grants the boost only while the lateral input is held.
    // Complete a chosen step even if cover interrupts sight mid-stride.
    if(sidestepping(p)&&dodgeSide&&!p.escape&&!k.snared) {
        cmd.buttons|=Sprint;cmd.strafe=dodgeSide;
        return done("sidestep");
    }
    dodgeSide=0;
    // Watch an actual retreat. A noisy position behind a tree is
    // enough for a search but cannot reveal velocity or direction.
    const bool closeView=sees&&other<7.5f;
    if(alien&&closeView&&recognition>reaction) {
        const float away=(rival.feet.x-feet.x)*rival.velocity.x+(rival.feet.z-feet.z)*rival.velocity.z;
        if(away>other*.81f)retreatTicks=std::min(60u,retreatTicks+lapse);
        else retreatTicks-=std::min(retreatTicks,lapse);
    } else retreatTicks=0;

    // Use recovery to break the straight pursuit. Steer towards the
    // selected patch of ground, even if the tree hides the rival again.
    const bool freeToLeave=m.phase==Phase::Hunt&&!p.escape&&!p.vault&&!k.snared&&
        !(m.remaining<=beaconTicks+25*tickRate&&onBeacon(w,p));
    const bool clearToMove=freeToLeave&&p.grounded;
    if(!clearToMove || (m.tick<cutUntil&&flatDistance(feet,cutTo)<.52f))cutUntil=0;
    const bool hurt=k.wound&&k.health<=58;
    const bool recover=closeView&&k.cooldown>=12&&k.hit&&
        (alien?hurt&&(k.goods[1]>=2||tracked):other<4.8f);
    // If the pulse is recharging, try to put real cover between us
    // and the observed hunter without abandoning the approach.
    const bool cross=alien&&sees&&other>11.f&&p.pulse&&!recovering(p)&&alarm&&k.health<=58;
    if(clearToMove&&sees&&recognition>reaction&&m.tick>=nextCut&&(recover||cross)) {
        // Check both sides. A wounded hunter only breaks off if the
        // destination actually hides it from the visible threat.
        const float axis=cross?bearing(feet,memory):bearing(memory,feet);
        const float first=((key^m.tick)&16u)?1.f:-1.f;
        float best=-1.e5f;
        const float stride=alien?4.9f:3.45f;
        for(float sign:{first,-first})for(float angle:{.68f,1.04f,1.41f}) {
            const float yaw=axis+sign*angle;
            Vec3 at{feet.x+stride*math::sin(yaw),feet.y,feet.z-stride*math::cos(yaw)};
            if(!freeStep(w,m,seat,at)||std::abs(at.y-feet.y)>1.26f||!straight(w,m,seat,feet,at))continue;
            const bool hidden=!lineOfSight(w,m,sight,above(at,1.27f));
            if(alien&&!hidden)continue;
            const float score=(hidden?3.f:0.f)+s.canopy(at)+.4f*math::sin(angle)-.32f*std::abs(at.y-feet.y);
            if(score>best){best=score;cutTo=at;}
        }
        nextCut=m.tick+(cross?75:alien?149:101);
        if(best>-1.e5f) {
            cutUntil=m.tick+(cross?45:alien?61:k.cooldown);
            nextPlan=0;
        }
    }
    if(m.tick<cutUntil) {
        const float run=bearing(feet,cutTo);
        face(alien||!sees?above(cutTo,1.2f):sight,true);
        cmd.forward=math::cos(run-cmd.yaw);
        cmd.strafe=math::sin(run-cmd.yaw);
        cmd.buttons|=Sprint;
        return done(alien?"withdraw":"break away");
    }
    // If there is no visible source, the warning can still be answered.
    // Hold a pulse at arm's length where its recovery would prevent a hit.
    if(alarm&&!p.pulse&&!k.snared&&(!sees||other>5.4f))cmd.buttons|=Focus;
    // A footfall below a platform is a poor reason to hold a corner.
    // Step clear after a stalled pursuit, then acquire the next sighting
    // from a fresh angle. Never abandon active control of the beacon.
    if(freeToLeave) {
        if(!perceived||flatDistance(lastSample,feet)>1.85f||k.hit||k.wound>48) {
            perceived=m.tick;lastSample=feet;
        }
        if(m.tick-perceived>(alien?176u:239u)+(key>>5)%68u) {
            float best=-1e6f;
            const float away=stimulus?bearing(memory,feet):p.yaw;
            for(int j=0;j<12;++j) {
                const float offset=(j+(key&1?1:-1)*.44f)*(tau/12);
                const float angle=away+offset;
                const auto dx=math::sin(angle),dz=-math::cos(angle);
                Vec3 at{feet.x+dx*4.8f,feet.y,feet.z+dz*4.8f};
                if(!freeStep(w,m,seat,at))continue;
                Vec3 near{feet.x+dx*1.6f,feet.y,feet.z+dz*1.6f};
                const float score=math::cos(offset)+.66f*std::abs(math::sin(offset))+
                    (freeStep(w,m,seat,near)?3.f:0.f)+(straight(w,m,seat,feet,at)?4.f:0.f);
                if(score>best){best=score;refuge=at;}
            }
            if(best>-1e5f)listenUntil=m.tick+58;
            perceived=m.tick;nextPlan=0;
        }
        if(m.tick<listenUntil && flatDistance(feet,refuge)>.71f) {
            face(above(refuge,1.34f));
            const float dir=bearing(feet,refuge)-cmd.yaw;
            cmd.forward=math::cos(dir);cmd.strafe=math::sin(dir);
            if(cmd.forward>.65f)cmd.buttons|=Sprint;
            return done("reposition");
        }
    }
    // Keep cover for a recent sighting or a warning. A quiet approach to
    // a glass bed may still collect the glass the hunter came to find.
    const bool hidden=alien&&k.shade&&m.phase==Phase::Hunt;
    const bool needGlass=plan.bond!=BondPlan::None&&!k.bonded()&&k.goods[2]<2;
    const bool undisturbed=(!stimulus||m.tick-stimulus>3*tickRate)&&!tracked&&!k.wound;
    if(m.tick>=nextDecision&&(!hidden||(needGlass&&undisturbed))) {
        // A delayed inventory may still show the last cache as available.
        // Wait for that pickup to settle, but allow a different one now.
        const int site=fieldPickup(w,m,seat);
        if(site>=0&&(site!=lastPickup||m.tick>=nextDecision+15)&&
           (!hidden||resource(w,m,unsigned(site)).type==Material::Glass)) {
            cmd.buttons|=Interact;
            lastPickup=site;
            nextDecision=m.tick+7;
        }
    }
    // Keep two fibre for treatment or a bond. Make space as soon
    // as there is enough left for a single ring.
    const bool supplies=k.goods[0]&&k.goods[1]>2;
    const float watchRange=supplies?11.f:7.f;
    const bool offCooldown=m.tick>=buildAttempt;
    auto craft=[&](int index) {
        Vec3 v{};
        if((cmd.buttons&craftMask)||!offCooldown||craftCheck(w,m,seat,recipes[index],v)!=FieldEvent::None)return false;
        cmd.buttons|=recipes[index].action;buildAttempt=m.tick+16;
        return true;
    };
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
        const bool alert=!duel||recognition>reaction;
        if(alien) {
            if(gap>3.6f)walk(target);
            else {
                face(target,true);
                // During recovery a backing rival can lead us along the
                // same line over and over. Approach one shoulder instead.
                if(duel&&alert&&retreatTicks>=10&&k.cooldown>3&&gap<3.35f&&!k.snared&&p.grounded) {
                    const float first=((key^(m.tick+k.cooldown))&64u)?1.f:-1.f;
                    const float turn=std::clamp(1.45f-.61f*(gap-clawReach(m,p)),.52f,1.68f);
                    for(float sign:{first,-first}) {
                        const float yaw=cmd.yaw+sign*turn;
                        const Vec3 to{feet.x+2.f*math::sin(yaw),feet.y,feet.z-2.f*math::cos(yaw)};
                        if(!straight(w,m,seat,feet,to))continue;
                        cmd.forward=math::cos(turn);cmd.strafe=sign*math::sin(turn);
                        cmd.buttons|=Sprint;
                        return done("circle");
                    }
                }
                if(gap>clawReach(m,p)-.36f)cmd.forward=1;
                if(duel&&gap>clawReach(m,p)+.46f)cmd.buttons|=Sprint;
                if(duel&&rival.feet.y-feet.y>.71f&&gap>1.f&&p.grounded) {
                    cmd.forward=1;cmd.buttons|=Jump;
                }
                if(!duel&&beast->warn&&beast->warn<21&&beast->warn>4)cmd.forward=-1;
            }
            float arc=std::abs(std::remainder(bearing(feet,target)-cmd.yaw,tau));
            if(arc<1.02f&&alert&&gap<clawReach(m,p)+.63f)cmd.buttons|=Strike;
            if(duel&&!p.pulse&&gap>8&&gap<19&&alert&&(!k.hushed()||k.shade<56||tracked))
                cmd.buttons|=Focus;
            else if(duel&&gap>(k.hushed()?10.f:16.f)&&!(cmd.buttons&Focus)&&!recovering(p)&&!k.wound&&
                    (s.canopy(feet)>.56f||(k.hushed()&&k.shade>25))&&
                    (k.hushed()||tactic!=Tactic::Rush||gap>45.f))
                cmd.buttons|=Crouch;
        } else {
            face(target,true);
            // When a visible pursuit closes, use a spare ring during
            // recovery. Leave time to react and keep the treatment reserve.
            if(duel&&alert&&supplies&&k.cooldown&&gap>4.2f&&gap<9.f&&
               arcToRival<.39f&&m.tick>=regroupUntil&&craft(2)) {
                regroupUntil=m.tick+11*tickRate;
                cmd.forward=-1;
                return done("guard snare");
            }
            if(duel&&alert&&supplies&&gap<watchRange)cmd.forward=-1.f;
            else if(gap<7.f)cmd.forward=-.71f;
            if(duel&&gap<4.f&&alert&&seenTicks>23&&p.focus<.57f&&
               !p.burst&&!p.sideHeld&&p.grounded&&!k.snared) {
                const float first=(key&1)?1.f:-1.f;
                for(float sign:{first,-first}) {
                    const Vec3 to{feet.x+2.31f*sign*math::cos(cmd.yaw),feet.y,
                                  feet.z+2.31f*sign*math::sin(cmd.yaw)};
                    if(!straight(w,m,seat,feet,to))continue;
                    cmd.buttons|=Sprint;cmd.strafe=dodgeSide=sign;cmd.forward=0;
                    return done("sidestep");
                }
            }
            if(alert) {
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
        return done(duel?(alien?"close":"track"):
                    isGloam(unsigned(beast-m.field.bears.data()))?"gloam":"ratchet");
    }
    const bool start=m.phase==Phase::Prepare;
    if(!p.deployed&&!p.recalled&&k.goods[0]>=2&&k.goods[1]>=1) {
        if(craft(0))return done("shelter");
    }
    // A recall consumes the original workbench. A hunter carrying glass
    // still has to move the last few metres back to the starting camp.
    const auto home=w.spawns[seat].feet;
    const bool upgrade=!start&&plan.bond!=BondPlan::None&&!k.bonded()&&k.goods[1]>=2&&k.goods[2]>=2;
    if(upgrade) {
        // Recover a quiet observation point after a recall. Ambush and
        // stalk routes rely on holding still under cover from the outset.
        const bool quietRoute=tactic==Tactic::Stalk||tactic==Tactic::Ambush;
        const bool adaptive=alien?(quietRoute&&!(key&64u)&&!p.recalled):
                                  (quietRoute||(p.recalled&&tactic!=Tactic::Rush));
        const bool quiet=plan.bond==BondPlan::Shroud||(plan.bond==BondPlan::Auto&&adaptive);
        if(craft(quiet?6:5))return done(quiet?"shroud":"bond");
        if(p.escape||flatDistance(feet,home)<19.f) {
            walk(home,false);
            return done("resupply");
        }
    }
    if(start&&k.harvests<6&&flatDistance(feet,home)<18.f) {
        // Choose which arm of the camp to clear first. A defensive route
        // favors the wood for a ward, a quiet route the extra fibre.
        const bool wood=tactic==Tactic::Ambush||(tactic!=Tactic::Stalk&&(key&32u));
        const auto first=wood?Material::Wood:Material::Fibre;
        float best=1e4f;Vec3 target{};
        for(unsigned j=unsigned(seat)*6;j<unsigned(seat+1)*6;++j) {
            if(m.field.collected(j))continue;
            const auto& site=s.caches[j];
            const float cost=flatDistance(site.feet,feet)-(site.type==first?3.9f:0.f);
            if(cost<best){best=cost;target=site.feet;}
        }
        if(best<100) {
            if(flatDistance(target,feet)>1.85f)walk(target,false);else face(target);
            return done("gather");
        }
    }
    if(start&&p.deployed&&k.goods[0]>=2&&k.harvests>=6&&!m.field.walls[seat][0].active&&
       flatDistance(feet,p.shelter)<13.f&&craft(1))return done("fortify");
    if(!start&&!p.escape&&m.tick>=lureUntil&&k.goods[1]>(k.bonded()?0:2)&&
       std::abs(feet.z-w.divideZ)<33.f&&(!stimulus||m.tick-stimulus>42)&&craft(4)) {
        lureUntil=m.tick+(41+key%29)*tickRate;
        return done("echo");
    }
    // Watch the break in cover briefly before following a lost trail.
    // A stocked hunter can spend a little longer covering the retreat.
    const auto patience=hard?39u:easy?10u:(tactic==Tactic::Rush?12u:22u);
    const float trailGap=flatDistance(feet,memory);
    if(!start&&!alien&&!p.escape&&stimulus&&m.tick-stimulus<patience+(supplies?16u:0u)&&
       trailGap<14.f&&m.remaining>beaconTicks) {
        face(above(memory,1.14f),true);
        if(trailGap<watchRange)cmd.forward=-1;
        if(supplies&&m.tick>=regroupUntil&&craft(2)) {
            regroupUntil=m.tick+11*tickRate;
            return done("guard snare");
        }
        return done("guard trail");
    }
    if(!start&&stimulus&&m.tick-stimulus<690&&
       (trailGap>1.29f||std::abs(memory.y-feet.y)>2.4f)) {
        walk(memory);
        return done("search");
    }
    // Both starting camps are self-sufficient. Search the wooded edge
    // before the bell and rotate across the guarded glass bank afterwards.
    if(start) {
        const float route=tactic==Tactic::Flank?45.f:tactic==Tactic::Ambush?-27.f:
                          tactic==Tactic::Stalk?22.f:6.f;
        // Keep a flank on the near side of the crossing for both camps.
        // The same absolute waypoint would send only the south hunter
        // diagonally across the entire valley during preparation.
        if(!hasStart) {
            // Choose a clear spot under the canopy near the intended route.
            const float x=-side*(route+float(int((key>>8)%21)-10));
            const float z=w.divideZ+side*(splitZone+8.f);
            startSite={x,0,z};
            float best=-100.f;
            for(int i=-2;i<=2;++i)for(int j=-1;j<=2;++j) {
                Vec3 spot{x+5.f*i,0,z+4.f*side*j};
                if(!freeStep(w,m,seat,spot))continue;
                const float score=s.canopy(spot)-.093f*std::abs(i)-.08f*std::abs(j);
                if(score>best){best=score;startSite=spot;}
            }
            hasStart=true;
        }
        const auto staging=startSite;
        const auto elapsed=islandPrep-m.remaining;
        const bool extra=elapsed>52*tickRate&&m.remaining>46*tickRate&&!rival.ready;
        const bool homeward=extra&&!returned&&elapsed>=119*tickRate&&elapsed<184*tickRate;
        if(homeward&&flatDistance(feet,home)<16.f) {
            if(!m.field.rings[seat][0].active&&k.goods[0]>1&&k.goods[1]>2&&craft(2))return done("guard camp");
            if(!m.field.walls[seat][1].active&&k.goods[0]>2&&craft(1))return done("reinforce");
            returned=true;routeId=0;
        }
        const auto station=homeward?home:staging;
        if(k.harvests>=6&&elapsed>8*tickRate&&m.remaining>49*tickRate&&
           k.harvests<(extra?20:9)&&!rival.ready) {
            // Choose a known, affordable stop along the route. During a
            // human's extended prep, explore a wider part of our own side.
            if(routeId&&m.field.collected(routeId-1)) {routeId=0;switchAt=0;}
            if(m.tick>=switchAt) {
                const auto stale=routeId;
                routeId=0;switchAt=m.tick+60;
                float best=1e5f;
                const float remaining=flatDistance(feet,station);
                for(unsigned j=12;j<cacheCount-20;++j) {
                    const auto& site=s.caches[j];
                    if(j+1==stale||m.field.collected(j)||!homeSide(w,seat,site.feet.z,2.4f))continue;
                    if(k.goods[unsigned(site.type)]>=bagLimit)continue;
                    const float dist=flatDistance(feet,site.feet);
                    const float extraMetres=dist+flatDistance(site.feet,station)-remaining;
                    const float price=dist+extraMetres*.24f+(site.type==Material::Wood&&!k.goods[0]?-17.f:0.f);
                    if(price>=best||dist>(extra?104.f:68.f)||extraMetres>(extra?120.f:13.f))continue;
                    best=price;routeId=j+1;
                    switchAt=m.tick+150+unsigned(12*dist);
                }
            }
            if(routeId) {
                const auto stop=s.caches[routeId-1].feet;
                walk(stop);
                return done("forage");
            }
        }
        if(extra) {
            if(homeward&&!returned) {walk(home);return done("return to camp");}
            const int sweep=int((watchSide+(key>>7))%4);
            const auto lookout=Vec3{staging.x+float(sweep%2?52:-43),0,
                staging.z+side*float((sweep>=2?92:26)+(key>>3)%19)};
            if(flatDistance(feet,lookout)<3.3f||m.tick>=coverCheck) {
                ++watchSide;coverCheck=m.tick+28*tickRate;
            }
            walk(lookout);return done("scout");
        }
        if(elapsed>56*tickRate&&m.remaining>10*tickRate&&!rival.ready) {
            const auto lookout=Vec3{staging.x+float(watchSide%2?29:-31),0,
                                   staging.z+side*float((key>>3)%13)};
            if(flatDistance(feet,lookout)<3.2f){++watchSide;nextPlan=0;}
            walk(lookout,false);
            if(alien)cmd.buttons|=Crouch;
            return done("lookout");
        }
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
    // Keep one free slot in the ranged hunter's kit for a pursuit.
    const auto& rings=m.field.rings[seat];
    const bool spare=alien?!rings.back().active:!rings[0].active&&!rings[1].active;
    if(k.goods[0]&&k.goods[1]&&spare&&m.tick>=regroupUntil&&
       std::abs(feet.z-w.divideZ)<38&&craft(2)){
        regroupUntil=m.tick+11*tickRate;
        return done("snare");
    }
    if(m.remaining<=beaconTicks+25*tickRate) {
        if(onBeacon(w,p)){face(above({1.8f,2.f,w.divideZ-side*10.f},1.2f));return done("beacon");}
        walk(w.beacon);
        return done("beacon");
    }
    // Some hunters bank their find, others contest the crossing. Stop
    // the return trip when the beacon becomes the last objective.
    const bool early=(tactic==Tactic::Ambush||tactic==Tactic::Flank);
    if(!p.escape&&!k.bonded()&&plan.bond!=BondPlan::None&&k.goods[1]>=2&&
       ((early&&!m.field.collected(cacheCount-2)&&m.huntElapsed<39*tickRate)||
        (upgrade&&flatDistance(feet,Island::pool)<flatDistance(feet,home)-21.f&&m.huntElapsed<264*tickRate))) {
        walk(Island::pool);
        return done("rain hall");
    }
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
    // Two mirrored patrols can miss each other indefinitely. Search the
    // far camp once, then alternate a shared set of known river crossings,
    // cache clearings and lookouts. No location comes from the other seat.
    const std::array<Vec3,8> river{{{32,0,3},{-15.f,0,11.f},{-7.f,0,-58.f},
        {30.f,0,-36.f},{22.f,0,31.f},{-11.f,0,64.f},{-21.4f,0,20.f},{6.f,0,-22.f}}};
    auto landmark=[&] {
        if(leg<tour.size())return tour[leg];
        const unsigned index=leg-unsigned(tour.size());
        const unsigned offset=(key>>14)%8;
        return river[(offset+(alien?7u:1u)*index)%8];
    };
    if(!began)began=m.tick;
    if(flatDistance(feet,landmark())<3.6f||m.tick-began>(leg<tour.size()?90u:25u)*tickRate) {
        ++leg;began=m.tick;
    }
    if(leg>=tour.size()&&m.tick-began<(tactic==Tactic::Ambush?239u:120u)) {
        const auto arc=1.96f*math::sin(.034f*(m.tick-began));
        cmd.yaw=direction(p.yaw,bearing(feet,w.beacon)+arc,.055f*lapse);
        if(alien)cmd.buttons|=Crouch;
        else cmd.buttons|=Scope;
        perceived=m.tick;
        return done("watch crossing");
    }
    walk(landmark());
    return done("patrol");
}
} // namespace undertow
