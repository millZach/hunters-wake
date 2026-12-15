#include "geometry.hpp"
#include <numbers>
#include <vector>

namespace undertow {
namespace {
using namespace sim;

float yawTo(Vec3 a, Vec3 b) { return sim::math::atan2(b.x-a.x,a.z-b.z); }

float turn(float yaw, float target,unsigned ticks=1) {
    float diff = std::remainder(target-yaw,2*std::numbers::pi_v<float>);
    const float limit=3.7f*dt*float(ticks);
    return yaw + std::clamp(diff,-limit,limit);
}

// Keep the full footprint clear while cutting a corner. A near grid point
// is not a reason to cross the next face before reaching its tangent.
bool flatPath(const World& w,const Match& m,Vec3 p,Vec3 target) {
    if(std::abs(p.y-target.y)>.1f)return true;
    const auto steps=std::clamp(int(flatDistance(p,target)/.145f)+1,1,12);
    for(int i=1;i<steps;++i) {
        const float t=float(i)/steps;
        Vec3 at{sim::math::lerp(p.x,target.x,t),p.y,sim::math::lerp(p.z,target.z,t)};
        if(!fits(w,m,at,standing))return false;
    }
    return true;
}

// Two layers preserve both routes where the bridge crosses the underpass.
// Build only for obstructed paths, using the current shelters as obstacles.
std::vector<Vec3> route(const World& w, const Match& m, int seat, Vec3 goal,
                        std::vector<Vec3>& cells,std::uint64_t& cached) {
    auto start = m.players[seat].feet;
    if (std::abs(start.y-goal.y) < .2f) {
        const int samples = static_cast<int>(flatDistance(start,goal)/.25f)+1;
        bool clear = true;
        for (int j = 1; j <= samples; ++j) {
            const float t = static_cast<float>(j)/samples;
            Vec3 v{sim::math::lerp(start.x,goal.x,t),start.y,sim::math::lerp(start.z,goal.z,t)};
            if (!fits(w,m,v,standing)) { clear = false; break; }
            if (start.y > 1.f) {
                bool supported = false;
                for (const auto& b : w.solids)
                    if (overlaps(b,v,0,0) && std::abs(top(b,v)-v.y)<.2f) supported = true;
                if (!supported) { clear = false; break; }
            }
        }
        if (clear) return {goal};
    }

    auto base = bounds(w);
    if(w.land) {
        // Inside the station both modes use the same platform, ramps and
        // underpass. Restrict the fine grid to that original concrete slab.
        for(const auto& b:w.solids)if(b.shape==Shape::Solid&&b.hi.y<=.05f&&
           overlaps(b,w.beacon,0,0)&&b.hi.x-b.lo.x>30) {base=b;break;}
    }
    constexpr float spacing = .75f;
    const int nx = static_cast<int>((base.hi.x-base.lo.x)/spacing);
    const int nz = static_cast<int>((base.hi.z-base.lo.z)/spacing);
    if (nx <= 0 || nz <= 0 || nx > 256 || nz > 256) return {goal};
    struct Node { Vec3 feet{}; int prev{-1}; bool open{}; };
    std::vector<Node> grid(2*nx*nz);
    int root = -1;
    float best = 1e6f;
    auto distance = [](Vec3 a, Vec3 b) {
        const float x = a.x-b.x, z = a.z-b.z, y = a.y-b.y;
        return x*x+z*z+4*y*y;
    };
    // Static walkable layers survive rematches on the same cooked map.
    // Re-evaluate the divide and player-built cover on every path request.
    // Uncooked fixture maps have no identity and are deliberately rebuilt.
    if(!w.mapId || cached!=w.mapId || cells.size()!=grid.size()) {
        cached=w.mapId;
        cells.assign(grid.size(),Vec3{0,base.hi.y-1,0});
        const Match empty{};
        for (int z = 0; z < nz; ++z) for (int x = 0; x < nx; ++x) {
            Vec3 v{base.lo.x+(x+.5f)*spacing,base.hi.y,base.lo.z+(z+.5f)*spacing};
            float upper=v.y;
            for (const auto& b : w.solids)
                if(overlaps(b,v,0,0))upper=std::max(upper,top(b,v));
            const int id=2*(z*nx+x);
            if(fits(w,empty,v,standing))cells[id]=v;
            if(upper>v.y+eps) {
                v.y=upper;
                if(fits(w,empty,v,standing))cells[id+1]=v;
            }
        }
    }
    for(int id=0;id<int(cells.size());++id) {
        const auto v=cells[id];
        if(v.y<base.hi.y || (m.phase==Phase::Prepare&&!homeSide(w,seat,v.z,radius)))continue;
        bool free=true;
        for(const auto& hunter:m.players)if(hunter.deployed) {
            const auto b=cover(hunter.shelter);
            if(overlaps(b,v)&&v.y<b.hi.y-eps&&v.y+standing>b.lo.y+eps)free=false;
        }
        if(m.wild)for(const auto& row:m.field.walls)for(const auto& part:row)if(part.active) {
            const auto b=cover(part.at);
            if(overlaps(b,v)&&v.y<b.hi.y-eps&&v.y+standing>b.lo.y+eps)free=false;
        }
        if(!free)continue;
        grid[id]={v,-1,true};
        const float cost=distance(v,start);
        if(cost<best){best=cost;root=id;}
    }
    if (root < 0) return {goal};
    std::vector<int> queue{root};
    grid[root].prev = root;
    int end = root;
    best = distance(grid[root].feet,goal);
    for (std::size_t head = 0; head < queue.size(); ++head) {
        int id = queue[head], cell = id/2;
        for (int stride : {-1,1,-nx,nx}) {
            if ((stride == -1 && cell%nx == 0) || (stride == 1 && cell%nx == nx-1)) continue;
            int next = 2*(cell+stride);
            if (next < 0 || next >= static_cast<int>(grid.size())) continue;
            for (int k : {next,next+1}) {
                auto& node = grid[k];
                if(!node.open || node.prev!=-1)continue;
                const float rise=node.feet.y-grid[id].feet.y;
                // A grid edge spans several motor ticks. Its height change
                // may exceed one step along a ramp, never across its side.
                if(rise>stepHeight && rise<=.35f) {
                    bool slope=false;
                    for(const auto& b:w.solids) {
                        if(b.shape!=Shape::Ramp)continue;
                        const bool along=std::abs(b.climb)==1?std::abs(stride)==1:std::abs(stride)==nx;
                        if(along&&(overlaps(b,node.feet,0,0)||overlaps(b,grid[id].feet,0,0))) {
                            slope=true;
                            break;
                        }
                    }
                    if(!slope)continue;
                }
                // Low cargo can be traversed. Do not connect floors across
                // the high walkway. A vault still needs a legal landing when
                // the pilot reaches the face and commits to the move.
                if(std::abs(rise)>.35f &&
                   (m.phase!=Phase::Hunt || std::abs(rise)>1.76f ||
                    std::min(node.feet.y,grid[id].feet.y)>base.hi.y+.08f ||
                    std::abs(rise)<.58f))continue;
                if(rise>.54f) {
                    // Reject jumps into a narrow corner or beneath a ceiling.
                    // The landing must lie on the same top surface as the node.
                    const auto approach=grid[id].feet;
                    const Vec3 landing{approach.x+(node.feet.x-approach.x)*1.38f,node.feet.y,
                                       approach.z+(node.feet.z-approach.z)*1.38f};
                    bool room=false;
                    for(const auto& b:w.solids)
                        if(b.shape==Shape::Solid && std::abs(b.hi.y-node.feet.y)<eps &&
                           overlaps(b,landing,-.174f,-.174f)) {room=true;break;}
                    if(!room || !fits(w,m,landing,standing+.062f))continue;
                }
                node.prev = id;
                queue.push_back(k);
                const float cost = distance(node.feet,goal);
                if (cost < best) { best = cost; end = k; }
            }
        }
    }
    if (end == root) return {goal};
    std::vector<Vec3> path;
    if (distance(grid[end].feet,goal)<.72f) path.push_back(goal);
    for (int id=end;id!=root;id=grid[id].prev) path.push_back(grid[id].feet);
    if(!path.empty() && !flatPath(w,m,start,path.back()))path.push_back(grid[root].feet);
    std::reverse(path.begin(),path.end());
    return path;
}
} // namespace
namespace {
unsigned mix(unsigned x) {
    x ^= x>>16; x *= 0x7feb352dU; x ^= x>>15; x *= 0x846ca68bU;
    return x^(x>>16);
}
bool closeTo(Vec3 p, Vec3 b, float tolerance) {
    return flatDistance(p,b) < tolerance && std::abs(p.y-b.y)<.53f;
}
float angleDelta(float x) {return std::remainder(x,2*std::numbers::pi_v<float>);}
// Watch the current bearing. Body facing and travel direction are independent.
void look(Input& cmd, const Hunter& p, Vec3 target, float ticks, float error=0.f) {
    if(cmd.buttons&Jump)return;
    const float direction=sim::math::atan2(cmd.strafe,cmd.forward)+cmd.yaw;
    // Preserve movement direction while turning. Combining a full sidestep
    // with retreat can exceed unit length before the view-space rotation.
    const float amount=std::min(1.f,sim::math::hypot(cmd.strafe,cmd.forward));
    const float distance=flatDistance(p.feet,target);
    const float yaw=yawTo(p.feet,target)+error;
    const float pitch=sim::math::atan2(target.y-eyes(p).y,distance);
    const float limit=3.55f*dt*ticks;
    cmd.yaw=angleDelta(p.yaw+std::clamp(angleDelta(yaw-p.yaw),-limit,limit));
    cmd.pitch=p.pitch+std::clamp(pitch-p.pitch,-.65f*limit,.65f*limit);
    cmd.forward=amount*sim::math::cos(direction-cmd.yaw);
    cmd.strafe=amount*sim::math::sin(direction-cmd.yaw);
}
// A threatened pilot samples reachable points around its current stance.
// Work from a remembered bearing. A hidden rival cannot steer this decision.
enum class MoveTo { Shelter, LureExit };
bool nearbyHide(const World& w,const Match& m,int seat,Vec3 threat,Vec3& hide,
                MoveTo purpose=MoveTo::Shelter) {
    const auto start=m.players[seat].feet;
    const auto base=bounds(w);
    const bool exit=purpose==MoveTo::LureExit;
    // A lure is a place to watch at a distance for Kestrel. Mantle
    // needs a short crossing from cover to the source of the sound.
    const bool closeRange=m.players[seat].role==Role::Alien;
    float best=1.e6f;
    for(int i=0;i<16;++i) {
        const float angle=i*std::numbers::pi_v<float>*.125f;
        const float dx=sim::math::sin(angle)*.59f,dz=sim::math::cos(angle)*.59f;
        Vec3 p=start;
        for(int j=1;j<=(exit && !closeRange?17:12);++j) {
            p.x+=dx;p.z+=dz;
            const float step=supportOffset(w,m,p);
            // An unsupported point returns the maximum foot drop. Skip
            // those edges instead of steering over the side of the deck.
            if(step<=-.16f || step>.19f)break;
            p.y+=step;
            if(!overlaps(base,p,-radius,-radius) || std::abs(p.y-start.y)>.64f ||
               !fits(w,m,p,standing))break;
            if(j<(exit?(closeRange?8:11):2))continue;
            const bool exposed=lineOfSight(w,m,above(threat,eyeStanding),above(p,eyeLow));
            const float progress=flatDistance(p,threat)-flatDistance(start,threat);
            if(exit) {
                // Leave the false footsteps off one shoulder. Prefer cover
                // and a view back at the bait, even in an empty courtyard.
                const bool watches=lineOfSight(w,m,above(p,eyeLow),above(start,1.3f));
                const float cost=(exposed?2.5f:0.f)+(watches?0.f:2.f)+
                    (closeRange?.41f*std::abs(progress):-.29f*progress)+.37f*std::abs(j-(closeRange?9:15));
                if(cost<best){hide=p;best=cost;}
                continue;
            }
            if(exposed)continue;
            const bool tall=!lineOfSight(w,m,above(threat,eyeStanding),above(p,eyeStanding));
            const float cost=(tall?0.f:2.4f)+j*.54f+(m.players[seat].role==Role::Alien?.25f:-.61f)*progress;
            if(cost<best){hide=p;best=cost;}
            break;
        }
    }
    return best<1.e5f;
}

// Plan the return point once per approach. Choose legal ground in the lane
// of interest, with a route out after recall and room to reach a spare cell.
bool planShelter(const World& w,const Match& m,int seat,unsigned seed,Tactic tactic,
                 float lane,Vec3& approach) {
    const auto floor=bounds(w);
    const float sign=north(w,seat)?-1.f:1.f;
    const float depth=tactic==Tactic::Ambush?13.9f:tactic==Tactic::Rush?7.4f:
                      tactic==Tactic::Flank?12.3f:10.4f;
    const auto start=m.players[seat].feet;
    auto prospect=m;
    auto& builder=prospect.players[seat];
    builder.yaw=sign<0?std::numbers::pi_v<float>:0.f;
    builder.grounded=true;
    const Vec3 gate{lane,floor.hi.y+eyeStanding,w.divideZ-sign*4.f};
    float best=-1.e6f;
    for(unsigned i=0;i<40;++i) {
        const auto r=mix(seed^mix(i+1));
        const float x=lane+.01f*float(int(r%1001)-500);
        const float d=depth+.01f*float(int((r>>10)%661)-330);
        builder.feet={x,floor.hi.y,w.divideZ+sign*(d+2.05f)};
        const auto at=builder.feet;
        Vec3 returnPoint;
        if(d<5.4f || !overlaps(floor,at,-.88f,-.88f) || !fits(w,m,at,standing) ||
           !canPlace(w,prospect,seat,returnPoint))continue;
        bool blocks=false;
        for(unsigned n=0;n<supplyCount;++n)
            if(m.pickupOwner[n]<0 && flatDistance(returnPoint,w.pickups[n])<1.86f)blocks=true;
        if(blocks)continue;
        // Ambushers and stalkers want a break in the sightline. Aggressive
        // pilots trade that for a direct crossing after the first exchange.
        const bool hidden=!lineOfSight(w,m,gate,above(returnPoint,eyeLow));
        const float score=(hidden?(tactic==Tactic::Rush?-.7f:1.5f):0.f)+
            float(r>>20)*.001f-.25f*std::abs(x-lane)-.32f*std::abs(d-depth)-
            .09f*flatDistance(at,start);
        if(score>best){best=score;approach=at;}
    }
    return best>-1.e5f;
}

// Probe the flank from both sides of its cover. A fixed destination can
// fall inside cargo, which strands a pilot trying to start a vault during
// preparation. Use only the island and built shelters to pick a position.
Vec3 flankStart(const World& w,const Match& m,int seat,unsigned key,bool east) {
    const auto& player=m.players[seat];
    const bool alien=player.role==Role::Alien;
    const float sign=north(w,seat)?-1.f:1.f;
    const float lane=east?15.86f:-11.97f;
    const auto floor=bounds(w);
    Vec3 best=player.feet;
    float score=-1.e6f;
    for(unsigned i=0;i<24;++i) {
        const auto r=mix(key^mix(i+791));
        const float lateral=.01f*(int(r%552)-276);
        const float depth=11.8f+.01f*float((r>>10)%652);
        const Vec3 at{lane+lateral,floor.hi.y,w.divideZ+sign*depth};
        if(!overlaps(floor,at,-.76f,-.76f)||!fits(w,m,at,standing))continue;
        const auto ahead=Vec3{at.x,at.y,at.z-1.35f*sign};
        if(!flatPath(w,m,at,ahead)||!fits(w,m,ahead,standing))continue;
        const auto gate=Vec3{lane,floor.hi.y+eyeStanding,w.divideZ-4.7f*sign};
        const bool tucked=!lineOfSight(w,m,above(at,eyeLow),gate);
        const auto lean=Vec3{at.x+(east?-1.57f:1.57f),at.y,at.z};
        const bool canPeek=fits(w,m,lean,standing)&&flatPath(w,m,at,lean)&&
                           lineOfSight(w,m,above(lean,eyeStanding),gate);
        const float weight=1.87f*float(tucked==alien)+1.05f*float(canPeek)+.00049f*(r>>20)-
                            .38f*std::abs(lateral)-.31f*std::abs(depth-(alien?14.31f:16.45f));
        if(weight>score){best=at;score=weight;}
    }
    return best;
}

// Select a sheltered approach from actual obstacles, away from the previous
// exchange. A station rebuild can change the choices without a waypoint edit.
bool coverPoint(const World& w,const Match& m,Vec3 start,Vec3 threat,Vec3 previous,
                unsigned seed,float distanceWanted,Vec3& bestPoint) {
    const auto floor=bounds(w);
    float best=-1.e9f;
    unsigned choice=0;
    for(const auto& b:w.solids) {
        if(b.shape!=Shape::Solid || b.lo.y>floor.hi.y+.1f ||
           b.hi.y<floor.hi.y+.89f || b.hi.y>floor.hi.y+2.7f)continue;
        const float x=.5f*(b.lo.x+b.hi.x),z=.5f*(b.lo.z+b.hi.z);
        for(auto at:{Vec3{b.lo.x-.71f,floor.hi.y,z}, Vec3{b.hi.x+.71f,floor.hi.y,z},
                     Vec3{x,floor.hi.y,b.lo.z-.71f},Vec3{x,floor.hi.y,b.hi.z+.71f}}) {
            const auto hash=mix(seed^mix(++choice));
            const float dist=flatDistance(start,at);
            if(!overlaps(floor,at,-.55f,-.55f) || dist<4.4f || dist>27.f ||
               flatDistance(previous,at)<3.f || !fits(w,m,at,standing))continue;
            const bool covered=!lineOfSight(w,m,above(threat,eyeStanding),above(at,eyeLow));
            const float score=(covered?5.f:0.f)-.67f*std::abs(dist-distanceWanted)+
               .147f*std::min(19.f,flatDistance(threat,at))+.0033f*float(hash%1301);
            if(score>best){best=score;bestPoint=at;}
        }
    }
    return best>-1.e8f;
}
} // namespace

void PracticePilot::reset(std::uint32_t variation,PracticePlan nextPlan) {
    auto cells=std::move(walkable);
    const auto map=walkMap;
    *this=PracticePilot{};
    walkable=std::move(cells);walkMap=map;
    seed=variation;
    plan=nextPlan;
}

void PracticePilot::steer(const World& w, const Match& m, int seat, Input& cmd, Vec3 target, bool sprint) {
    const auto& p = m.players[seat];
    if (closeTo(p.feet,target,.35f)) return;
    if (m.tick>=nextPlan || !closeTo(goal,target,1.10f) || next>=path.size()) {
        goal=target;
        path=route(w,m,seat,target,walkable,walkMap);
        next=0;
        nextPlan=m.tick+37;
    }
    while(next+1<path.size() && closeTo(p.feet,path[next],.38f)) {
        if(!closeTo(p.feet,path[next],.088f) && !flatPath(w,m,p.feet,path[next+1]))break;
        ++next;
    }
    Vec3 point=next<path.size()?path[next]:target;
    if(m.phase==Phase::Hunt && p.grounded && !p.vault && point.y-p.feet.y>.54f) {
        float wanted=yawTo(p.feet,point);
        Vec3 landing{};
        if(!p.crouched && flatDistance(p.feet,point)<1.19f &&
           std::abs(angleDelta(wanted-p.yaw))<.97f) {
            // If the approach drifted to the end of a row, angle the reach
            // inward so both feet fit. A rejected landing remains solid.
            for(float angle:{0.f,.19f,-.19f,.39f,-.39f,.59f,-.59f,.77f,-.77f}) {
                auto test=p;test.yaw=wanted+angle;
                if(!vaultTarget(w,m,seat,test,landing)||std::abs(landing.y-point.y)>.16f)continue;
                wanted=test.yaw;
                const float gap=std::abs(angleDelta(wanted-p.yaw));
                if(gap<3.7f*dt*turnTicks) {
                    cmd.buttons=Jump;
                    nextPlan=0;
                }
                break;
            }
        }
        faceLedge=cmd.yaw=turn(p.yaw,wanted,turnTicks);
        approachingLedge=true;
        cmd.forward=1;
        return;
    }
    // Move through unobstructed runs of cells without stair-stepping the view.
    for (std::size_t j=next+1; j<path.size() && j<=next+4; ++j) {
        if(std::abs(path[j].y-point.y)>.51f)break;
        Vec3 d{path[j].x-p.feet.x,0,path[j].z-p.feet.z};
        Vec3 e{point.x-p.feet.x,0,point.z-p.feet.z};
        if (std::abs(e.x*d.z-e.z*d.x)>.16f || !flatPath(w,m,p.feet,path[j])) break;
        point=path[j];
    }
    const float dir=yawTo(p.feet,point);
    cmd.yaw=turn(p.yaw,dir,turnTicks);
    cmd.forward=sim::math::cos(dir-cmd.yaw);
    cmd.strafe=sim::math::sin(dir-cmd.yaw);
    if (sprint && flatDistance(p.feet,target)>1.65f) cmd.buttons|=Sprint;
}

Input PracticePilot::samplePredicted(const World& w,const Match& received,int seat,const Hunter& local) {
    if(seat<0||seat>1)return {};
    auto sight=received;
    auto& p=sight.players[seat];
    if(p.recalled==local.recalled && p.role==local.role) {
        p.feet=local.feet;p.velocity=local.velocity;p.yaw=local.yaw;p.pitch=local.pitch;
        p.grounded=local.grounded;p.crouched=local.crouched;
        p.burst=local.burst;p.sideHeld=local.sideHeld;
        p.vault=local.vault;p.vaultFrom=local.vaultFrom;p.vaultTo=local.vaultTo;
    }
    return sample(w,sight,seat);
}

Input PracticePilot::sample(const World& w,const Match& m,int seat) {
    if(w.land)return range(w,m,seat);
    if (seat<0 || seat>1) return {};
    const auto& p=m.players[seat];
    if (round!=m.round || last>m.tick || m.phase==Phase::Waiting || !p.active) {
        reset(seed,plan);
        round=m.round;
        key=mix(seed^(m.round*0x82a2b175u)^(p.role==Role::Alien?0xdb64f113u:0x5ec2a6bbu));
        routeId=key%4;
        tactic=plan.tactic==Tactic::Auto?Tactic(1+mix(key^0xde73aa11u)%4):plan.tactic;
        lastProgress=p.feet;
        last=m.tick;
    } else if (last==m.tick) return previous;
    const auto ticks=std::clamp(m.tick-last,1u,5u);
    last=m.tick;
    turnTicks=ticks;approachingLedge=false;
    Input cmd{p.ack+1,0,0,p.yaw,p.pitch*.91f,0};
    auto done=[&](const char* what) {
        if(approachingLedge) {
            // Clear crouch before the jump. Looking around should not steer
            // the pilot away from the ledge on its last approach step.
            cmd.forward=1;cmd.strafe=0;cmd.yaw=faceLedge;cmd.buttons&=Jump;
            what="vault approach";
        }
        // Turning towards a waypoint can briefly turn a sprint into a
        // sideways sprint. Reserve the one-shot step for a chosen escape.
        if(m.phase==Phase::Hunt && p.role==Role::Cyborg && !dodgeSide && !p.burst && dodgeInput(cmd))
            cmd.buttons&=~Sprint;
        // Commit on an approach to a recent sight or sound. Don't consult
        // the position of a rival who is out of view.
        if(p.role==Role::Alien && m.phase==Phase::Hunt && !p.escape && !m.players[1-seat].escape &&
           stimulus && m.tick-stimulus<90 && (!heard || m.tick>=notice) &&
           flatDistance(p.feet,memory)<3.6f)
            cmd.buttons|=Strike;
        intent=what;previous=cmd;return cmd;
    };
    if(m.phase==Phase::Result) {cmd.buttons=Ready;return done("ready");}
    if(m.phase==Phase::Waiting || !p.active) return done("waiting");
    if(p.vault){cmd.pitch=p.pitch;return done("vault");}
    const float sign=north(w,seat)?-1.f:1.f;
    const bool alien=p.role==Role::Alien;
    const bool rookie=plan.difficulty==Difficulty::Relaxed;
    const bool veteran=plan.difficulty==Difficulty::Veteran;
    const bool ambush=tactic==Tactic::Ambush;
    const bool flanking=tactic==Tactic::Flank;
    const bool rushing=tactic==Tactic::Rush;
    const bool stalking=tactic==Tactic::Stalk;
    auto yard=[&](float x,float depth,float y=0.f){return Vec3{x,y,w.divideZ+sign*depth};};
    constexpr float lanes[]{-8.25f,7.5f,12.97f,1.8f};

    if(m.phase==Phase::Prepare) {
        if(!p.deployed && !p.carrying) {
            if(nearbyPickup(w,m,seat)>=0) {cmd.buttons=Interact;return done("collect");}
            float best=1e6f;
            Vec3 target{};
            for(int i=0;i<int(w.pickups.size());++i) {
                if(m.pickupOwner[i]!=-1 || !homeSide(w,seat,w.pickups[i].z,.01f)) continue;
                const float d=flatDistance(p.feet,w.pickups[i]);
                if(d<best) {best=d;target=w.pickups[i];}
            }
            if(best<1e6f){steer(w,m,seat,cmd,target);return done("salvage");}
        }
        if(p.carrying && !hasLure(p)) {
            const float face=sign<0?std::numbers::pi_v<float>:0.f;
            if(!buildUntil || m.tick>=buildUntil) {
                // Keep multiple fallback patterns. Usually return through a
                // different lane, occasionally stay close to the chosen flank.
                const bool cross=mix(key^0xa261bd3fu)%4!=0;
                const float flank=routeId%2?(cross?-5.4f:15.f):(cross?8.6f:-11.3f);
                const float lane=flanking?flank:lanes[routeId];
                if(!planShelter(w,m,seat,mix(key^mix(++buildAttempt)),tactic,lane,buildSite))
                    buildSite=yard(p.feet.x<1.f?-3.1f:6.25f,12.6f);
                buildUntil=m.tick+tickRate*6;
                nextPlan=0;
            }
            if(!closeTo(p.feet,buildSite,.44f))steer(w,m,seat,cmd,buildSite);
            else {
                cmd.yaw=turn(p.yaw,face,ticks);
                if(std::abs(angleDelta(cmd.yaw-face))<.045f) {
                    auto trial=m;
                    trial.players[seat].yaw=cmd.yaw;
                    Vec3 plant;
                    if(canPlace(w,trial,seat,plant))cmd.buttons|=Shelter;
                    else buildUntil=0;
                }
            }
            return done("build");
        }
        if(p.deployed && m.players[1-seat].ready) {
            cmd.buttons=Ready;
            return done("ready");
        }
        // Decide whether to spend the remaining preparation time on a
        // second cell or go straight to cover. Never cross the closed gate.
        const bool automatic=plan.spare==SparePlan::Auto;
        const bool second=automatic?(!rushing && !rookie):plan.spare!=SparePlan::None;
        if(second && p.deployed && p.spare==Spare::Unspent && !hasLure(p) &&
           m.remaining>tickRate*(9+int((key>>6)%3))) {
            if(nearbyPickup(w,m,seat)>=0) {cmd.buttons=Interact;return done("pack lure");}
            float best=1e6f;Vec3 cache{};
            for(unsigned i=0;i<supplyCount;++i) {
                const auto point=w.pickups[i];
                if(m.pickupOwner[i]!=-1 || !homeSide(w,seat,point.z,.01f))continue;
                const float gap=flatDistance(p.feet,point);
                if(gap<best){best=gap;cache=point;}
            }
            if(best<25.f) {
                steer(w,m,seat,cmd,cache);
                return done("second cell");
            }
        }
        // Stalkers normally trade the false trail for quiet wading. Visit the
        // same face used for deployment and allow time to reach the gate.
        const bool fit=automatic?stalking:plan.spare==SparePlan::Seals;
        if(fit && hasLure(p) && p.deployed && m.remaining>7*tickRate) {
            const Vec3 service{p.shelter.x,p.shelter.y,p.shelter.z+2.05f*sign};
            if(!closeTo(p.feet,service,.45f))steer(w,m,seat,cmd,service);
            else {
                cmd.yaw=turn(p.yaw,yawTo(p.feet,p.shelter),ticks);
                if(canFitSeals(w,m,seat))cmd.buttons|=Interact;
            }
            return done("fit seals");
        }
        // Scout inside the home half, then set up behind a chosen lane. Vary
        // routes by round and role so swapping seats is consequential.
        const int until=m.remaining;
        const bool patrol=until>tickRate*9;
        const auto index=patrol?((m.remaining/(tickRate*8)+routeId)%4):routeId;
        Vec3 stage=yard(lanes[index],index==3?12.72f:7.40f);
        if(index==1) stage.x=8.92f;
        if(index==0) stage.x=-6.39f;
        if(index==2) stage.x=15.96f;
        if(!patrol) {
            // Pick a deliberate approach. An ambusher trades map control for
            // a view down a lane, with room to retreat into the next bay.
            if(ambush) {
                constexpr float watch[]{-12.11f,6.34f,16.62f,-2.36f};
                stage=yard(watch[index],alien?10.96f:14.47f);
            } else if(stalking) {
                constexpr float shadow[]{-9.68f,5.72f,15.88f,-2.64f};
                stage=yard(shadow[index],alien?12.64f:15.46f);
            } else if(flanking) {
                if(!hasStart || !fits(w,m,startSite,standing)) {
                    startSite=flankStart(w,m,seat,key,index%2!=0);
                    hasStart=true;
                    nextPlan=0;
                }
                stage=startSite;
            }
        }
        if(!closeTo(p.feet,stage,.65f)) {
            steer(w,m,seat,cmd,stage,until<tickRate*6);
            return done("scout");
        }
        const float scan=.31f*sim::math::sin(m.tick*.024f);
        cmd.yaw=turn(p.yaw,(sign<0?std::numbers::pi_v<float>:0.f)+scan,ticks);
        if(alien || !patrol)cmd.buttons|=Crouch;
        return done("watch");
    }

    const auto elapsed=huntTicks-m.remaining;
    if(!began) {began=m.tick;nextPlan=0;nextScan=0;nextDecision=m.tick;}
    // No position feeds into steering or aim without a sight or a sound.
    // Hearing uses coarse cells with occlusion, a range limit and staleness.
    const auto& other=m.players[1-seat];
    // A recall creates a conspicuous sound at both ends. Forget the previous
    // chase and use the remaining time to find a fresh approach. The chosen
    // destination never depends on the rival's new position.
    if((p.recalled&&!returned)||(other.recalled&&!lostRival)) {
        const auto threat=stimulus?memory:w.beacon;
        // Keep only the side of the entrance that just failed. A recall
        // gives no information about the opponent's next position.
        if(!returned && p.recalled && watchSide && stimulus && m.tick-stimulus<90 &&
           std::abs(memory.z-w.beacon.z)>.53f)
            breach=memory.z>w.beacon.z?1:-1;
        watchSide=0;switchAt=0;
        returned=p.recalled;lostRival=other.recalled;
        stimulus=0;saw=false;seenTicks=0;heard=false;concealUntil=0;warningSince=0;
        routeId=(routeId+1+(key>>19)%3)%4;
        nextPlan=0;leg=failures=0;hasSearch=false;listenUntil=lureUntil=0;lureHandled=p.spare==Spare::Lure;
        if(!coverPoint(w,m,p.feet,threat,waypoint,mix(key+m.tick/57),p.escape?13.3f:11.7f,waypoint))
            waypoint=yard(p.feet.x<4.f?12.6f:-9.62f,14.7f);
        regroupUntil=m.tick+tickRate*(rushing?10u:stalking?16u:ambush?19u:13u)+key%137;
    }
    const auto rival=bodyOrigin(other);
    const float bearing=angleDelta(yawTo(p.feet,rival)-p.yaw);
    const float range=flatDistance(p.feet,rival);
    const Vec3 chest=above(rival,height(other)*.70f);
    // The same binary warning a human hears. No access to the rival's
    // precise progress, aim input or cooldown is needed to time a response.
    if(!alien || other.focus<=0)warningSince=0;
    else if(!warningSince)warningSince=m.tick;
    const auto warned=warningSince?m.tick-warningSince:0;
    const bool open=lineOfSight(w,m,eyes(p),chest);
    // Give both hunters the same sight limit in relaxed practice.
    // Kestrel picks up movement sooner on a rush than when watching a lane.
    const float sight=rookie?23.f:veteran?36.f:32.f;
    const bool sees=range<sight && (std::abs(bearing)<(rookie?.91f:1.02f) || range<1.35f) &&
        open; // The shimmer is visible. It prevents a tag, not observation.
    const float speed=sim::math::hypot(other.velocity.x,other.velocity.z);
    const float audible=other.splashing?18.f:veiled(other)?14.f:quietWading(m,other)?2.25f:
        (!other.grounded||other.crouched||speed<1.f)?0.f:speed>4.5f?10.f:5.5f;
    const unsigned relaxedReaction=alien?26u:rushing?19u:24u;
    const unsigned reaction=(rookie?relaxedReaction:veteran?8u:(alien?13u:11u))+(key>>10)%(rookie?16u:veteran?9u:13u)
        +(sees && other.crouched && range>7.f ? unsigned(std::min(29.f,.82f*range)):0u);
    if(sees){
        if(!saw)perceived=m.tick;
        saw=true;
        seenTicks=m.tick-perceived;
        // A new glimpse is not actionable until the reaction delay expires.
        // Even the fastest practice rival must visually reacquire a lost track.
        if(seenTicks>=reaction) {
            listenUntil=0;
            if(m.tick>=nextScan || seenTicks==reaction || heard || !stimulus) {
                lastSample=memory=rival;
                const unsigned cadence=rookie?(alien?6:4):veteran?2:3;
                nextScan=m.tick+cadence+((!alien && range<6.45f)?0:(key>>8)%5);
            }
            stimulus=m.tick;
            heard=false;
        }
    } else {
        saw=false;
        seenTicks=0;
        if(m.tick>=nextScan) {
            auto point=rival;
            float strength=audible*(open?1.f:.51f)-range;
            if(lureBeat(other)>=0) {
                const auto source=other.lureOrigin;
                const float reach=source.y<m.water?18.f:13.f;
                const float lureStrength=reach*(lineOfSight(w,m,eyes(p),above(source,.42f))?1.f:.51f)
                    -flatDistance(p.feet,source);
                if(lureStrength>strength){point=source;strength=lureStrength;}
            }
            if(strength>(rookie?2.1f:.0f)) {
                if(!heard || m.tick-stimulus>48)
                    notice=m.tick+(rookie?16u:veteran?6u:10u)+(key%6);
                memory={2.f*std::round(point.x*.5f),point.y>2.75f?3.6f:0.f,2.f*std::round(point.z*.5f)};
                stimulus=m.tick;heard=true;nextScan=m.tick+23;listenUntil=0;
            }
        }
    }
    if(sidestepping(p) && dodgeSide!=0) {
        // Commit to the clear side for the whole evasive step. Preserve
        // heading in world space even if the rival races past our shoulder.
        cmd.buttons=Sprint;cmd.strafe=dodgeSide;
        return done("sidestep");
    }
    dodgeSide=0;
    // A tracking tone can arrive from behind. It gives no bearing. Break
    // away on a late, sustained warning unless a clear reach is imminent.
    const bool identified=sees && seenTicks>=reaction;
    if(p.escape||other.escape) {
        // Contest a nearby beacon after a tag. If recalled, start back
        // once the public score shows that the rival is banking time.
        const bool secure=!rookie && beaconActive(m) && (other.escape?
            flatDistance(p.feet,w.beacon)<(alien?5.1f:13.f):m.control[1-seat]>=(alien?3:2)*tickRate);
        const bool holding=secure && onBeacon(w,p);
        const bool withdraw=identified && !rookie && !alien && range<9.f && !holding;
        const bool follow=alien && !rookie && identified && !holding && range<13.f &&
            std::max(p.escape,other.escape)<3*tickRate/2;
        if(follow)steer(w,m,seat,cmd,lastSample,range>5.f);
        else if(withdraw) {
            cmd.forward=-.85f;
            cmd.yaw=yawTo(p.feet,lastSample);
        } else if(secure && !holding)steer(w,m,seat,cmd,w.beacon);
        else if(!secure && !closeTo(p.feet,waypoint,.57f))steer(w,m,seat,cmd,waypoint);
        else {
            cmd.buttons=Crouch;
            auto watch=w.beacon;
            if(holding)watch.z+=p.feet.z>w.beacon.z?-5.f:5.f;
            look(cmd,p,above(watch,.81f),float(ticks));
        }
        // A recall cancels a track. A new sight or an audible
        // footstep can still inform the re-entry during the grace period.
        if(!approachingLedge && !rookie) {
            if(identified)look(cmd,p,above(lastSample,1.25f),float(ticks));
            else if(heard && m.tick>=notice && m.tick-stimulus<81u)
                look(cmd,p,above(memory,1.21f),float(ticks));
        }
        if(follow)return done("follow");
        if(withdraw)return done("give space");
        if(secure)return done(p.escape?"return":"secure");
        return done(p.escape?"escape":"reposition");
    }
    if(alien && !rookie && !p.pulse && warned>(veteran?30u:39u)+key%9 &&
       (!identified || flatDistance(p.feet,lastSample)>5.2f)) {
        cmd.buttons=Focus|Sprint;
        cmd.forward=1;
        if(identified)look(cmd,p,above(lastSample,1.31f),float(ticks));
        else cmd.strafe=(key&1024u)?.74f:-.74f;
        concealUntil=lureUntil=0;
        return done("break track");
    }
    if(!sees && p.grounded && hasLure(p) && !p.escape && !beaconActive(m) && !warned) {
        // Lose contact before laying a false trail. An unheard and unseen
        // opponent cannot influence this choice. If the lanes stay quiet,
        // bait the crossing instead of leaving footsteps at the spawn.
        const auto age=m.tick-stimulus;
        const float gap=flatDistance(memory,p.feet);
        const bool closeTrail=stimulus && age<(heard?153u:262u) && gap>4.f && gap<16.5f &&
            (heard?m.tick>=notice:age>17);
        const unsigned wait=(stalking?11u:ambush?9u:7u)*tickRate+key%121;
        const bool crossingQuiet=!stimulus && elapsed>wait && std::abs(p.feet.z-w.divideZ)<4.3f;
        if(closeTrail || crossingQuiet) {
            cmd.buttons=Shelter;
            return done("lure");
        }
    }
    // Only depart once the server confirms the lure. A delayed command
    // cannot make the pilot retreat to an imaginary decoy.
    if(p.lure && !lureHandled) {
        lureHandled=true;
        const auto threat=stimulus?memory:yard(1.8f,-9.f);
        if(!nearbyHide(w,m,seat,threat,refuge,MoveTo::LureExit) &&
           !coverPoint(w,m,p.feet,threat,p.feet,key,6.f,refuge))refuge=w.beacon;
        lureUntil=m.tick+tickRate*(alien?4u:6u)+key%44;
        concealUntil=0;nextPlan=0;
    }
    if((sees && seenTicks>=reaction) || warned || beaconActive(m))lureUntil=0;
    if(m.tick<lureUntil) {
        if(!closeTo(p.feet,refuge,.53f)) {
            steer(w,m,seat,cmd,refuge,false);
            // Crouching hides true footsteps while the lure makes noise.
            if(!(cmd.buttons&Jump))cmd.buttons|=Crouch;
        } else cmd.buttons=Crouch;
        Vec3 watch=heard && m.tick-stimulus<90 ? memory : p.lureOrigin;
        if(flatDistance(p.feet,p.lureOrigin)>1.8f)look(cmd,p,above(watch,1.36f),float(ticks));
        return done("leave lure");
    }
    const bool atStairs=p.feet.y>w.beacon.y-.94f && flatDistance(p.feet,w.beacon)<5.7f;
    // Kestrel needs room to establish a sightline. Use the public clock
    // to approach a little before the bell, unless still following a cue.
    const unsigned lead=42u+(key>>13)%86u;
    const bool approachBell=!alien && !rookie && m.remaining<=beaconTicks+lead &&
        (!stimulus || m.tick-stimulus>65);
    // A glimpse isn't a sighting yet. Switching to a stale regroup
    // waypoint during those frames can strand the pilot on the stairs.
    if((beaconActive(m)||approachBell) && !identified &&
       m.control[seat]<=m.control[1-seat]+m.remaining) {
        const bool holding=onBeacon(w,p);
        if(holding)cmd.buttons=Crouch;
        else steer(w,m,seat,cmd,w.beacon);
        if(!atStairs || approachingLedge) {
            if(!approachingLedge && !rookie && heard && m.tick>=notice &&
               m.tick-stimulus<83 && flatDistance(p.feet,memory)<10.f) {
                look(cmd,p,above(memory,1.21f),float(ticks));
                return done("check sound");
            }
            return done("beacon");
        }

        // A runner climbing the stairs or a lure may be directly behind.
        // Turn toward its coarse sound cell, never the unseen player's pose.
        // During visual acquisition keep watching the same entrance.
        const bool recent=stimulus && m.tick-stimulus<(heard?84u:109u);
        if(recent && (!heard || m.tick>=notice) && flatDistance(p.feet,memory)>.63f) {
            const float dz=memory.z-w.beacon.z;
            if(std::abs(dz)>1.f)watchSide=dz>0?1:-1;
            // A footfall under the deck precedes the head at the top
            // of the incline. Keep watching the same side through the climb.
            switchAt=m.tick+(heard && memory.y<w.beacon.y?68u:27u);
            auto cue=above(memory,1.21f);
            // A sound below the deck does not reveal a precise height.
            // Watch for a head breaking the skyline at the top of the ramp.
            if(heard && memory.y<w.beacon.y)cue.y=w.beacon.y+.46f;
            look(cmd,p,cue,float(ticks));
            if(std::abs(cmd.strafe)>.52f)cmd.buttons&=~Sprint;
            return done(heard?"guard sound":"guard last sight");
        }
        if(!holding)return done("beacon");

        // Face the two stair heads in turn. Dwell on each for a variable
        // time after the turn completes. Check a failed approach first.
        if(!watchSide)watchSide=breach?breach:(sim::math::cos(p.yaw)>=0?-1:1);
        if(switchAt && m.tick>=switchAt) {watchSide=-watchSide;switchAt=0;}
        auto stair=w.beacon;
        stair.z+=5.36f*watchSide;
        stair.y+=.61f;
        const float sway=.133f*sim::math::sin(.049f*m.tick+float(key%13));
        look(cmd,p,stair,float(ticks),sway);
        if(!switchAt && std::abs(angleDelta(cmd.yaw-yawTo(p.feet,stair)))<.213f)
            switchAt=m.tick+(rookie?85u:veteran?37u:55u)+mix(m.tick^key)%35;
        return done("guard stairs");
    }
    // Move into cover while a pulse is recovering. Let the other player
    // pass, then check a different angle instead of chasing a stale position.
    if(m.tick<concealUntil) {
        if(sees && seenTicks>=reaction && range<(alien?4.9f:3.f)) {
            concealUntil=0;
        } else {
            if(!closeTo(p.feet,refuge,.42f))steer(w,m,seat,cmd,refuge);
            else cmd.buttons=Crouch;
            if(alien)look(cmd,p,above(memory,1.37f),float(ticks));
            return done("cover");
        }
    }
    if(alien && !rookie && identified && m.tick>=coverCheck) {
        const bool recoveringInOpen=p.pulse && !veiled(p) &&
            range>(veteran?5.35f:6.35f) && warned>9;
        const bool danger=!rushing && range>(veteran?13.7f:11.9f) &&
            (warned>8 || (p.pulse && !veiled(p)));
        if(recoveringInOpen || danger) {
            coverCheck=m.tick+38;
            if(nearbyHide(w,m,seat,lastSample,refuge)) {
                concealUntil=m.tick+152u+(key%66);
                coverCheck=concealUntil+197;
                nextPlan=0;
            }
        }
    }
    const bool remembered=stimulus && m.tick-stimulus<(heard?125u:235u);
    if(sees && seenTicks>=reaction) {
        Vec3 aim=above(lastSample,height(other)*.70f);
        const float error=sim::math::sin((m.tick+key%201)*.091f)*(rookie?.036f:veteran?.024f:.031f+.003f*routeId);
        if(!alien) {
            // Preserve separation, particularly from a fast-moving shimmer.
            const float retreat=veiled(other)?(rookie?7.6f:veteran?14.2f:12.4f):
                                (rookie?(rushing?6.8f:flanking?8.7f:8.1f):veteran?18.5f:16.8f);
            if(range<retreat && p.grounded) {
                cmd.forward=rookie?-.81f:-1.f;
                cmd.strafe=sim::math::sin(.045f*m.tick+routeId)*(flanking?.78f:.52f);
                if(veiled(other) || range<3.f)cmd.buttons|=Sprint;
                // Check the retreat in body space before backing into
                // a crate. Prefer a clear shoulder when one is open.
                auto clear=[&](float f,float s) {
                    auto foot=p.feet;
                    const int steps=1+int(std::max(std::abs(f),std::abs(s))/.26f);
                    const float dx=(f*sim::math::sin(p.yaw)+s*sim::math::cos(p.yaw))/steps;
                    const float dz=(s*sim::math::sin(p.yaw)-f*sim::math::cos(p.yaw))/steps;
                    const auto floor=bounds(w);
                    // A single long probe treats the descent of a legal
                    // stair as a wall. Check tread-sized steps to each side.
                    for(int n=0;n<steps;++n) {
                        foot.x+=dx;foot.z+=dz;
                        if(!overlaps(floor,foot,-radius,-radius))return false;
                        foot.y+=supportOffset(w,m,foot);
                        if(!fits(w,m,foot,standing))return false;
                    }
                    return true;
                };
                // Do not drop a nearly complete track just to dodge. When a
                // rush can land first, check an entire stride and pass to one
                // side rather than backing up against cover.
                if(!rookie && !p.burst && !p.sideHeld && !p.crouched && p.focus<.52f &&
                   range<(veteran?2.93f:2.74f)) {
                    const float side=sim::math::sin(p.yaw)*other.velocity.z+sim::math::cos(p.yaw)*other.velocity.x;
                    const float bias=std::abs(side)>.36f?(side<0?1.f:-1.f):(key&128?1.f:-1.f);
                    for(float s:{bias,-bias}) {
                        if(!clear(0,1.96f*s))continue;
                        cmd.forward=0;cmd.strafe=dodgeSide=s;
                        cmd.buttons=Sprint;
                        return done("sidestep");
                    }
                }
                if(!clear(-.77f,cmd.strafe*.24f)) {
                    const float lateral=cmd.strafe<0?-1.f:1.f;
                    cmd.forward=-.13f;
                    cmd.strafe=clear(-.08f,lateral*.83f)?lateral:-lateral;
                }
            } else if(range>focusRange-.8f) steer(w,m,seat,cmd,lastSample,false);
            look(cmd,p,aim,float(ticks),error);
            if(!veiled(other) && range<=focusRange) cmd.buttons|=Focus;
            return done(veiled(other)?"evade":"track");
        }
        steer(w,m,seat,cmd,lastSample);
        // Pulse interrupts an incoming track. It prevents contact during the
        // burst, so reserve it for closing a gap or crossing exposed ground.
        // An experienced Mantle waits out more of an exposed track before
        // committing, saving the fastest part of the pulse for the gap.
        const float from=veteran?10.4f:rushing?14.4f:12.72f;
        if(!p.pulse && range>(rookie?7.1f:5.2f) &&
           (warned>(rookie?38u:veteran?39u:16u) || (range<from && range>8.f)))
            cmd.buttons|=Focus;
        if(flanking && range>6.8f && range<10.4f && veiled(p)) {
            const float direction=sim::math::atan2(cmd.strafe,cmd.forward)+(key&256?.28f:-.28f);
            cmd.forward=sim::math::cos(direction);cmd.strafe=sim::math::sin(direction);
        }
        if(range<2.f) {cmd.forward=1;cmd.strafe=0;cmd.yaw=yawTo(p.feet,lastSample);}
        look(cmd,p,aim,float(ticks));
        return done(veiled(p)?"surge":"chase");
    }
    if(remembered && (!heard || m.tick>=notice) && !closeTo(p.feet,memory,1.0f)) {
        if(!alien && heard && flatDistance(p.feet,memory)<(rookie?7.f:9.f)) {
            // Face a sound from cover before exposing the previous position.
            cmd.buttons=Crouch;
            look(cmd,p,above(memory,1.28f),float(ticks));
            return done("listen");
        }
        steer(w,m,seat,cmd,memory,alien && !heard);
        if(flatDistance(p.feet,memory)<6.5f)look(cmd,p,above(memory,1.33f),float(ticks));
        return done(heard?"listen":"investigate");
    }

    if(m.tick<regroupUntil && !stimulus) {
        if(!closeTo(p.feet,waypoint,.62f))steer(w,m,seat,cmd,waypoint,!stalking);
        else {
            cmd.buttons=Crouch;
            cmd.yaw=turn(p.yaw,yawTo(p.feet,w.beacon)+1.21f*sim::math::sin(.023f*m.tick),ticks);
        }
        return done("reposition");
    }
    // On a fast opening, cross at an angle and check the opposite stair
    // instead of running straight into an ambush under the deck.
    if(rushing && !alien && !rookie && p.grounded && !stimulus && elapsed<tickRate*10 &&
       std::abs(w.divideZ-p.feet.z)<3.86f && flatDistance(p.feet,w.beacon)>2.5f) {
        auto overlook=w.beacon;
        overlook.x+=p.feet.x<w.beacon.x?3.66f:-3.66f;
        steer(w,m,seat,cmd,overlook,false);
        if(std::abs(p.feet.z-w.divideZ)<1.6f)cmd.buttons|=Crouch;
        look(cmd,p,above(yard(w.beacon.x,-8.f),1.22f),float(ticks));
        return done("check lane");
    }
    // Sweep from cover before committing to a crossing. Follow the edge on
    // this side of the yard and look inwards at its blind corner.
    if(!stimulus && !rushing && elapsed<tickRate*33) {
        const auto hold=stalking?4u+(key>>17)%7:ambush?(alien || rookie?9u:6u)+(key>>13)%12:
                        flanking?1u+(key>>12)%5:0u;
        if(elapsed<hold*tickRate) {
            const float base=sign<0?std::numbers::pi_v<float>:0.f;
            float sweep=sim::math::sin(.021f*elapsed+.008f*float(key%159))*(ambush?.47f:.88f);
            if(p.feet.x<-9)sweep+=sign*.37f;
            if(p.feet.x>11)sweep-=sign*.42f;
            cmd.yaw=turn(p.yaw,base+sweep,ticks);
            if((elapsed/tickRate)%6<4)cmd.buttons|=Crouch;
            return done(ambush?"ambush":"listen");
        }
        if(flanking && !crossing && leg==0) {
            const bool east=p.feet.x>w.beacon.x;
            const auto route=yard(east?15.74f:-12.43f,6.55f);
            // A lure can change where we emerge. Commit from the current
            // flank instead of retracing a path across the exposed stairs.
            if(!lureHandled && elapsed<tickRate*6 && !closeTo(p.feet,route,1.2f)) {
                steer(w,m,seat,cmd,route,false);
                look(cmd,p,above(yard(2,-7),1.38f),float(ticks));
                return done("flank");
            }
            routeId=east?2:0;crossing=true;
            nextPlan=0;
        }
    }

    // Check the chosen crossing, the opposite approach and the vacant spawn.
    // After that, search around cover, salvage or the high crossing. A lost
    // sighting can change which cover is worth checking on the next pass.
    auto chooseSearch=[&] {
        const auto choice=mix(key^mix(leg+31*routeId));
        const auto enemyHome=w.spawns[1-seat].feet;
        const float depth=std::abs(enemyHome.z-w.divideZ)*.717f;
        const auto lane=lanes[routeId];
        if(stalking && !alien && !rookie && !returned && !lostRival && (routeId==1 || routeId==3)) {
            // Sweep the upper walkway before dropping to a blind crossing.
            const float side=routeId==1?1.f:-1.f;
            if(leg==0)return yard(w.beacon.x,12.51f);
            if(leg==1)return w.beacon;
            if(leg==2)return Vec3{w.beacon.x+side*5.51f,w.beacon.y,w.beacon.z};
        }
        if(leg==0)return routeId==3?w.beacon:yard(lane,-depth*.43f);
        if(leg==1)return yard(flanking?lanes[(routeId+2)%4]:lane,-depth);
        if(leg==2)return enemyHome;
        if(leg%7==3)return yard(w.beacon.x,-depth);
        if(leg%7==4)return w.beacon;
        const auto lastPoint=stimulus?memory:w.beacon;
        Vec3 spot{};
        if(leg%3 && coverPoint(w,m,p.feet,lastPoint,searchPoint,choice,
                               10.f+float(choice%12),spot))return spot;
        return w.pickups[(choice>>9)%w.pickups.size()];
    };
    if(m.tick>=nextDecision){
        if(closeTo(p.feet,lastProgress,.42f)) ++failures;
        else failures=0;
        lastProgress=p.feet;
        nextDecision=m.tick+60;
    }
    if(!hasSearch){searchPoint=chooseSearch();hasSearch=true;}
    if(closeTo(p.feet,searchPoint,.83f)||failures>=3) {
        ++leg;failures=0;nextPlan=0;
        if(leg%7==0)routeId=(routeId+1)%4;
        searchPoint=chooseSearch();
        // Stop under cover to listen and check over a shoulder. A fresh
        // sight or footstep interrupts this watch through the branches above.
        if(!rushing && (leg>=3 || (leg==1 && (stalking||ambush) && (returned||lostRival)))) {
            listenUntil=m.tick+tickRate*(ambush?4u:stalking?3u:1u)+mix(leg^key)%61;
            // An intentional pause cannot be diagnosed as a blocked route.
            // Start looking for forward progress only once travel resumes.
            nextDecision=listenUntil+tickRate;
        }
    }
    if(m.tick<listenUntil) {
        cmd.buttons=Crouch;
        const auto sightline=stimulus?memory:w.beacon;
        const float sweep=sim::math::sin(float(listenUntil-m.tick)*.03f+routeId)*1.31f;
        cmd.yaw=turn(p.yaw,yawTo(p.feet,sightline)+sweep,ticks);
        return done("watch");
    }
    const Vec3 point=searchPoint;
    const bool quiet=!rushing && ((alien && leg%3==0) || (stalking && leg%4<2)) && elapsed<34*tickRate;
    steer(w,m,seat,cmd,point,!quiet && (rushing || elapsed>34*tickRate));
    if(quiet&&!(cmd.buttons&Jump))cmd.buttons|=Crouch;
    if(sim::math::hypot(cmd.forward,cmd.strafe)>.1f){
        const float dir=cmd.yaw+sim::math::atan2(cmd.strafe,cmd.forward);
        const float scan=sim::math::sin(.043f*m.tick+routeId)*.56f+dir;
        look(cmd,p,above({p.feet.x+sim::math::sin(scan)*5.f,p.feet.y,p.feet.z-sim::math::cos(scan)*5.f},1.34f),float(ticks));
    }
    return done(quiet?"stalk":"sweep");
}
} // namespace undertow
