#include "motion.hpp"
#include "undertow/field.hpp"
#include "tracks.hpp"
#include <algorithm>

namespace undertow {
namespace {
using namespace glm;
// Begin lowering the wrists before reaching a crate. Sample the space
// on both sides at hand height, including the player's own shelter.
float armRoom(const World& w,const Match& m,const Hunter& p,float low) {
    if(p.vault)return 0;
    const float c=std::cos(p.yaw),s=std::sin(p.yaw);
    Vec3 start=p.feet;start.y+=1.12f-.475f*low;
    int clear=4;
    for(int side:{-1,1}) {
        const float x=(p.role==Role::Alien?.39f:.226f)*side;
        while(clear>0) {
            const float reach=.62f+.175f*clear;
            const Vec3 end{start.x+s*reach+c*x,start.y,start.z-c*reach+s*x};
            if(lineOfSight(w,m,start,end))break;
            --clear;
        }
    }
    return float(clear)*.25f;
}

// The movement controller runs on a continuous ramp. Only the visible
// feet should track the metal treads on top of it.
const Collider* staircase(const World& world,const Hunter& p) {
    if(!p.grounded)return nullptr;
    for(const auto& b:world.solids) {
        if(b.shape!=Shape::Ramp || p.feet.x<b.lo.x-.16f||p.feet.x>b.hi.x+.16f ||
           p.feet.z<b.lo.z-.45f||p.feet.z>b.hi.z+.45f)continue;
        const bool lateral=std::abs(b.climb)==1;
        const float q=lateral?(p.feet.x-b.lo.x)/(b.hi.x-b.lo.x):(p.feet.z-b.lo.z)/(b.hi.z-b.lo.z);
        const float t=std::clamp(b.climb<0?1.f-q:q,0.f,1.f);
        if(std::abs(std::lerp(b.lo.y,b.hi.y,t)-p.feet.y)<.18f)return &b;
    }
    return nullptr;
}
vec3 stepContact(const Collider& stair,const Hunter& p,vec3 sole) {
    const bool lateral=std::abs(stair.climb)==1;
    const float sign=stair.climb<0?-1.f:1.f;
    const float c=std::cos(p.yaw),s=std::sin(p.yaw);
    const vec3 uphill=sign*(lateral?vec3(c,0,-s):vec3(s,0,c));
    const float low=lateral?stair.lo.x:stair.lo.z,high=lateral?stair.hi.x:stair.hi.z;
    const float feet=lateral?p.feet.x:p.feet.z;
    const float x=sign*(feet-(sign>0?low:high))+dot(sole,uphill);
    const float height=stair.hi.y-stair.lo.y;
    // Dimensions match the folded nosing and grating in station.stairs.
    const float steps=std::max(1.f,std::round(height/(3.6f/21.f)));
    const float run=(high-low)/steps,rise=height/steps;
    vec3 offset(0);
    float y=stair.lo.y;
    if(x>=high-low)y=stair.hi.y;
    else if(x>0.f) {
        const float bias=p.role==Role::Alien?.043f:.069f;
        const float k=std::clamp(std::floor((x+bias)/run),0.f,steps-1);
        y+=rise*(k+.55f)+.009f;
        const float middle=run*(k+.52f);
        const float retreat=p.role==Role::Alien?.067f*std::max(0.f,uphill.z):0.f;
        offset=uphill*(middle-x-retreat);
    }
    offset.y=y-p.feet.y;
    return offset;
}

} // namespace

Gait planStride(const PoseFrame& v,int index,const BindPose& bind,const World& world) {
    const auto& p=v.match.players[index];
    const bool alien=p.role==Role::Alien;
    const float low=index==v.seat?v.localLow:v.remoteLow;
    const float stride=index==v.seat?v.localStride:v.stride;
    const float speed=p.vault?0.f:std::hypot(p.velocity.x,p.velocity.z);
    const float moving=std::clamp(speed/2.19f,0.f,1.f);
    const auto stairs=staircase(world,p);
    const float tuck=stairs?low:0.f;
    const float downhill=stairs?std::max(0.f,(std::abs(stairs->climb)==1?-std::sin(p.yaw):
                       std::cos(p.yaw))*(stairs->climb<0?-1.f:1.f)):0.f;
    Gait gait{};
    gait.tuck=tuck;
    gait.armRoom=armRoom(world,v.match,p,low);
    gait.low=low;
    gait.ready=p.active && p.grounded && !p.vault;
    gait.onSoil=gait.ready && world.land && !stairs &&
        (std::abs(p.feet.x-3.f)>20.5f || std::abs(p.feet.z+2.f)>24.5f) &&
        std::abs(world.land->elevation(p.feet.x,p.feet.z)-p.feet.y)<.19f;
    // Inverse heading transforms world velocity into body-local travel.
    const vec3 along=vec3(std::cos(p.yaw)*p.velocity.x+std::sin(p.yaw)*p.velocity.z,0,
                           -std::sin(p.yaw)*p.velocity.x+std::cos(p.yaw)*p.velocity.z)/std::max(.05f,speed);
    gait.active=p.active;
    const float weight=std::min(1.f,speed/1.23f);
    gait.drive={std::min(1.f,speed/6.6f),moving,along.x*weight,-along.z*weight,
                gait.ready?1.f:0.f,!p.grounded&&p.active&&!p.vault?1.f:0.f};
    // Sample the confirmed wound and ease it between snapshots. Both
    // shoulders and carried gear use the same weight transfer.
    if(v.match.wild&&!p.vault&&!p.escape)
        gait.reaction=glm::smoothstep(61.f,78.f,float(p.pack.wound))*
                      (1.f-glm::smoothstep(79.f,85.f,float(p.pack.wound)));
    // A visible reach makes Kestrel brace. If the rival disappears the
    // arms still have to come back down from the last visible posture.
    const auto& other=v.match.players[1-index];
    const auto& attacker=alien?p:other;
    const int target=attacker.pack.target;
    const bool animal=v.match.wild&&target>=0&&target<int(herdSize);
    if(!alien && other.active && !p.escape && !animal) {
        const auto gap=xyz(bodyOrigin(other))-xyz(bodyOrigin(p));
        if(length(gap)<=(v.match.wild?clawReach(v.match,other):reachStart)+.24f) {
            const float facing=gap.x*std::sin(p.yaw)-gap.z*std::cos(p.yaw);
            gait.guard=glm::smoothstep(.09f,.58f,facing)*v.contactReach;
        }
    }
    // Keep a separate lane for each sole. Shorten lateral ground contact
    // instead of clamping a planted foot while the body keeps travelling.
    const float lateral=std::abs(along.x);
    const float open=(alien?.059f:.102f)*lateral;
    const float halfWidth=(alien?.094f:.047f)+open;
    const float strideLength=strideMetres(speed);
    const auto stanceAt=[&](float travel) {
        float span=stairs?.386f:.724f;
        if(gait.onSoil&&moving>.01f) {
            // Sample the slope at heel strike, rather than under the
            // moving pelvis. The loaded foot then cannot creep across a
            // ridge as the ground changes beneath the other leg.
            const auto bed=[&](float offset) {
                const auto k=(travel+offset)/speed;
                return world.land->elevation(p.feet.x+p.velocity.x*k,p.feet.z+p.velocity.z*k);
            };
            const float rise=std::abs(bed(.61f)-bed(-.61f));
            span*=1.f-.451f*glm::smoothstep(.19f,1.f,rise);
        }
        const float support=std::min(span,2*halfWidth/std::max(.01f,lateral));
        return std::min(.57f,support/strideLength);
    };
    for(int s=0;s<2;++s) {
        const float side=s?1.f:-1.f;
        const int thigh=s?17:13;
        // Retract a planted foot at precisely the body's translation speed.
        // Use a shorter stance phase at a sprint so the leg can still reach.
        const float cycle=glm::fract(stride/6.2831853f+s*.5f+.19f);
        const float stance=stanceAt(-cycle*strideLength);
        const float swingT=std::clamp((cycle-stance)/(1-stance),0.f,1.f);
        const auto walk=motion::sample(motion::walk,swingT);
        const auto sprint=motion::sample(motion::sprint,swingT);
        const float flight=glm::smoothstep(3.f,6.6f,speed);
        const float plant=glm::smoothstep(.08f,1.14f,speed);
        const float phase=plant*(cycle<stance?1-2*cycle/stance:std::lerp(walk.c,sprint.c,flight));
        const float strideSpan=swingT>.0f&&gait.onSoil?
            std::lerp(stance,stanceAt((1.f-cycle)*strideLength),glm::smoothstep(.12f,.91f,swingT)):stance;
        const float travel=phase*strideLength*strideSpan*.5f;
        const float airborne=std::lerp(walk.a,sprint.a,flight)*moving*(1-.61f*lateral);
        const float toePitch=std::lerp(walk.b,sprint.b,flight)*moving*(stairs?.099f:alien?.72f:.87f)*(-along.z);
        const vec3 soleRest{bind[thigh+3].x,0,alien?-.098f:-.052f};
        const auto base=soleRest+vec3(side*((alien?.057f:.031f)*low+.036f*tuck+open*plant),0,
                                        .017f*low-.074f*side*along.x*plant);
        vec3 sole=base+along*travel;
        // Leave a half step between planted feet in a standing rest pose.
        // The stair solver chooses its own treads and both legs stay planted.
        if(!stairs && p.grounded) {
            const float stagger=alien?.144f*(1-low):std::lerp(.108f,.152f,low);
            sole.z+=side*(1-plant)*stagger;
        }
        const float width=alien?.166f:.15f;
        float liftFoot=std::max(airborne*(alien?.77f:1.f),width*std::abs(std::sin(toePitch)));
        if(stairs) {
            const float start=(stance*.5f-cycle)*strideLength*plant;
            const auto contact=stepContact(*stairs,p,base+along*start);
            const auto next=stepContact(*stairs,p,base+along*(start+strideLength*plant));
            const float edge=std::min(swingT,1-swingT);
            // Leave the tread vertically before crossing the next lip.
            // Integrate a quadratic ease into constant horizontal speed.
            const float duration=std::lerp(.167f,.097f,flight);
            const float advance=edge<duration?edge*edge*edge/(3*duration*duration):edge-duration*(2.f/3);
            const float glide=advance/(1-duration*(4.f/3));
            const float progress=swingT<.5f?glide:1-glide;
            gait.treads[s]={p.feet.y+contact.y,p.feet.y+next.y,progress,0};
            sole=base+along*start+mix(contact,next+along*(strideLength*plant),progress);
            // The uphill lip needs immediate clearance. At the opposite
            // end there is room to lower the heel over a longer arc.
            const float nearLip=next.y>contact.y?swingT:1-swingT;
            const float height=glm::smoothstep(0.f,.64f*duration,nearLip)*
                               glm::smoothstep(0.f,.174f,1-nearLip);
            liftFoot=plant*height*.175f+airborne*.146f;
        } else if(p.grounded&&!gait.onSoil) {
            const float c=std::cos(p.yaw),z=std::sin(p.yaw);
            const auto ground=Vec3{p.feet.x+c*sole.x-z*sole.z,p.feet.y,p.feet.z+z*sole.x+c*sole.z};
            float offset=supportOffset(world,v.match,ground);
            if(offset<=-.159f) {
                // The toe may project beyond the ledge when the heel still
                // has support. Probe the foot pad before dropping that foot.
                const auto centre=Vec3{(ground.x+p.feet.x)*.5f,p.feet.y,(ground.z+p.feet.z)*.5f};
                offset=std::max(offset,supportOffset(world,v.match,centre));
            }
            sole.y+=offset;
        }
        sole.y+=liftFoot;
        // Mantle's high hock folds independently of the toes. Kestrel's
        // rigid boot rotates as a single unit through heel strike.
        const float fold=std::lerp(.397f*low,-.176f,downhill);
        const float roll=alien?toePitch*.26f+fold+.258f*std::sin(3.14159f*swingT)*plant:toePitch;
        gait.feet[s]={sole,toePitch,roll,phase};
    }
    // Carry the foot that is already in front through the stop. Otherwise
    // slowing to zero sends it backwards to the default idle stance.
    if(!alien||!gait.ready||stairs||v.contactReach<.12f)return gait;
    const auto& last=v.gait[index];
    const bool caught=v.match.outcome==Outcome::Contact&&v.match.winner==index;
    const auto at=animal?v.match.field.bears[target].feet:other.feet;
    const float gap=length(xyz(at)-xyz(p.feet));
    const float span=clawReach(v.match,p);
    const float ready=(1.f-glm::smoothstep(span,span+.09f,gap))*
                      (1.f-glm::smoothstep(2.25f,5.4f,speed));
    const float step=caught?1.f:glm::smoothstep(.192f,.756f,v.contactReach)*ready;
    if(step<.001f)return gait;
    const int lead=last.lead?last.lead:(last.ready&&last.feet[1].sole.z<last.feet[0].sole.z?1:-1);
    const float depth=std::clamp(gap-.493f,.268f,.354f)-.038f*low;
    const float width=.232f+.051f*low;
    const float c=std::cos(p.yaw),s=std::sin(p.yaw);
    const auto toe=Vec3{p.feet.x+c*lead*width+s*(depth+.158f),p.feet.y,
                        p.feet.z+s*lead*width-c*(depth+.158f)};
    auto start=p.feet,end=toe;
    start.y+=.078f;end.y+=.078f;
    if(std::abs(supportOffset(world,v.match,toe))>.032f ||
       !lineOfSight(world,v.match,start,end))return gait;

    // The trailing foot steps under the body before the loaded one
    // comes back. Keep the planted toe fixed while its heel rises.
    const float age=caught?v.finishAge:0.f;
    const float front=step*(1-glm::smoothstep(.29f,.603f,age));
    const float rear=step*(1-glm::smoothstep(.082f,.29f,age));
    gait.lead=front>.001f?lead:0;
    gait.load=front;
    for(int j=0;j<2;++j) {
        const int side=j?1:-1;
        auto& foot=gait.feet[j];
        const bool forward=side==lead;
        const float blend=forward?front:rear;
        const float lift=forward?.072f:(caught?.081f:.015f);
        const float heel=forward?0.f:.213f*rear;
        vec3 target{side*(forward?width:.216f+.057f*low),0,forward?-depth:.046f-.127f*low};
        foot.sole=mix(foot.sole,target,blend);
        foot.sole.y+=lift*4*blend*(1.f-blend)+.119f*std::sin(heel);
        foot.sole.z+=.119f*(std::cos(heel)-1.f);
        foot.roll=std::lerp(foot.roll,.397f*low+(forward?-.067f:-.278f),blend);
        foot.pitch=std::lerp(foot.pitch,0.f,blend)-heel;
    }
    return gait;
}

void advanceStride(PoseFrame& v,const std::array<BindPose,2>& rigs,const World& world,float delta) {
    for(int i=0;i<2;++i) {
        const auto& p=v.match.players[i];
        auto& previous=v.gait[i];
        auto next=planStride(v,i,rigs[int(p.role)],world);
        if(next.active)next.guard=std::max(next.guard,previous.guard-4.65f*delta);
        if(previous.active && next.active) {
            if(v.match.wild) {
                // A first snapshot or recalled pose already has a known
                // guard. Only limit the rise during a continuous approach.
                next.guard=std::min(next.guard,previous.guard+8.5f*delta);
                const float speed=next.reaction>previous.reaction?38.f:19.f;
                next.reaction=std::lerp(previous.reaction,next.reaction,1-std::exp(-speed*delta));
            }
            // Preserve upper body momentum on an abrupt stop, turn or
            // first vault tick, without delaying the player's view.
            const float response=next.drive.moving<previous.drive.moving&&next.ready?7.5f:10.9f;
            next.drive.easeFrom(previous.drive,1-std::exp(-response*delta));
            if(!p.vault)next.armRoom=std::clamp(next.armRoom,previous.armRoom-6.75f*delta,previous.armRoom+4.7f*delta);
            // Release a crouch at the same speed even if a jump or vault
            // takes the feet off the floor halfway through standing up.
            next.low=std::clamp(next.low,previous.low-5.3f*delta,previous.low+5.3f*delta);
        }
        // Redirecting a stride can select another tread during a single
        // tick. Limit the correction before inverse kinematics so the leg
        // lengths remain exact. Preserve the analytical stance on level runs.
        if((previous.ready && next.ready)||p.vault) {
            const float speed=std::hypot(p.velocity.x,p.velocity.z);
            const float travel=delta*(3.15f+.718f*speed);
            next.tuck=std::clamp(next.tuck,previous.tuck-9*delta,previous.tuck+9*delta);
            for(int j=0;j<2;++j) {
                const auto& a=previous.feet[j];
                auto& b=next.feet[j];
                const auto& old=previous.treads[j];
                auto& now=next.treads[j];
                const bool landing=now.progress<old.progress-.5f;
                const bool shifted=std::abs((landing?old.to:old.from)-now.from)>.02f ||
                    (!landing && std::abs(old.to-now.to)>.02f);
                now.redirect=shifted?.135f:std::max(0.f,old.redirect-delta);
                // Leave the authored lift and landing intact on a steady run.
                const auto d=b.sole-a.sole;
                if(now.from>=0 && now.redirect==0) {
                    if(old.redirect==0 || length(d)<=travel)continue;
                    now.redirect=delta;
                }
                if(const auto metres=length(d);metres>travel)b.sole=a.sole+d*(travel/metres);
                // Absorb the change in support over the last part of the
                // downswing. A last-moment drop would pull the torso with it.
                const float descent=delta*(1.73f+.293f*speed);
                b.sole.y=std::max(b.sole.y,a.sole.y-descent);
                b.pitch=std::clamp(b.pitch,a.pitch-10*delta,a.pitch+10*delta);
                b.roll=std::clamp(b.roll,a.roll-10*delta,a.roll+10*delta);
                b.phase=std::clamp(b.phase,a.phase-24*delta,a.phase+24*delta);
            }
        }
        previous=next;
    }
}
} // namespace undertow
