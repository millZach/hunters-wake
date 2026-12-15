#include "motion.hpp"
#include "gear.hpp"
#include "undertow/field.hpp"
#include "tracks.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <algorithm>
#include <cmath>

namespace undertow {
namespace {
using namespace glm;
using Pose=std::span<mat4,jointCount>;
mat4 move(vec3 p) {return translate(mat4(1),p);}
vec3 point(const mat4& m,vec3 p) {return vec3(m*vec4(p,1));}
mat4 spin(vec3 pivot,vec3 angles){
    return move(pivot)*mat4_cast(quat(angles))*move(-pivot);
}
vec3 perpendicular(vec3 n) {
    return normalize(cross(n,std::abs(n.x)<.8f?vec3(1,0,0):vec3(0,1,0)));
}
mat4 alignBone(vec3 from,vec3 to,vec3 root,vec3 tip) {
    const vec3 a=normalize(to-from),b=normalize(tip-root);
    vec3 axis=cross(a,b);
    const float dotAB=std::clamp(dot(a,b),-1.f,1.f);
    const quat q=dotAB<-.99999f?angleAxis(3.14159265f,perpendicular(a)) :
        normalize(quat(1+dotAB,axis.x,axis.y,axis.z));
    return move(root)*mat4_cast(q)*move(-from);
}
struct FootPlacement {
    vec3 ankle{},toe{};
    float pitch{},bank{},hock{};
};
vec3 rollFoot(vec3 offset,float pitch,float bank) {
    float c=std::cos(pitch),s=std::sin(pitch);
    const float x=offset.x,y=c*offset.y-s*offset.z;
    return {x*std::cos(bank)-y*std::sin(bank),x*std::sin(bank)+y*std::cos(bank),
            s*offset.y+c*offset.z};
}
// Fit the planted shoe or toe pad to a patch of real island terrain. The
// pad spans several ground triangles at a crease. Measure the remaining
// clearance at the rim after the rotation, then let the ankle and hip follow.
float plantOnBank(const Island& island,const Hunter& p,vec3& sole,float& pitch,float& roll) {
    const bool alien=p.role==Role::Alien;
    const float c=std::cos(p.yaw),s=std::sin(p.yaw);
    const auto bed=[&](float x,float z) {
        x+=sole.x;z+=sole.z;
        return island.elevation(p.feet.x+c*x-s*z,p.feet.z+s*x+c*z)-p.feet.y;
    };
    const float base=bed(0,0);
    const float front=alien?.129f:.122f,back=alien?.073f:.137f;
    const float side=alien?.111f:.061f;
    const float forward=(bed(0,-front)-bed(0,back))/(front+back);
    const float across=(bed(side,0)-bed(-side,0))/(2*side);
    const float load=1.f-glm::smoothstep(.018f,.202f,sole.y);
    const float bank=std::clamp(std::atan(across),-.551f,.551f)*load;
    const float slope=std::clamp(std::atan(forward*std::cos(bank)),-.716f,.716f)*load;
    float support=base;
    for(float x:{-side,side})for(float z:{-front,back}) {
        const auto edge=rollFoot({x,0,z},slope,bank);
        support=std::max(support,bed(edge.x,edge.z)-edge.y);
    }
    sole.y+=std::clamp(std::lerp(base,support,load),-.479f,.547f);
    pitch+=slope;
    roll+=slope*(alien?.44f:1.f);
    return bank;
}
void leg(Pose skin,const BindPose& bind,int i,const FootPlacement& goal,float side,float bend) {
    const vec3 target=goal.ankle;
    const auto hip=xyz(bind[i]),knee=xyz(bind[i+1]),ankle=xyz(bind[i+2]),foot=xyz(bind[i+3]);
    const vec3 root=point(skin[0],hip);
    const float upper=distance(hip,knee),lower=distance(knee,ankle);
    // Two-link inverse kinematics. Bias the knee towards the direction of
    // travel, with clearance between knees in the crouched stance.
    const vec3 dir=normalize(target-root);
    float reach=std::clamp(length(target-root),std::abs(upper-lower)+.0001f,upper+lower-.0001f);
    // Transport the rest bend along the shortest arc. A fixed hinge axis
    // flips when a raised digitigrade ankle passes close to that axis.
    const auto rotation=dir.y>.99999f?quat(0.f,1.f,0,0):normalize(quat(1-dir.y,-dir.z,0,dir.x));
    const vec3 across=rotation*normalize(vec3(side*(.09f+.54f*bend),0,-1));
    const float along=(upper*upper-lower*lower+reach*reach)/(2*reach);
    const float push=std::sqrt(std::max(0.f,upper*upper-along*along));
    const vec3 joint=root+dir*along+across*push;
    const vec3 end=root+dir*reach;
    skin[i]=alignBone(hip,knee,root,joint);
    skin[i+1]=alignBone(knee,ankle,joint,end);
    const auto toe=goal.toe+(end-target);
    skin[i+2]=goal.bank!=0?move(end-ankle)*spin(ankle,{goal.hock,0,goal.bank}):
                          alignBone(ankle,foot,end,toe);
    skin[i+3]=move(toe-foot)*spin(foot,{goal.pitch,0,goal.bank});
}

mat3 handBasis(vec3 direction,vec3 back) {
    const vec3 y=normalize(direction),z=normalize(cross(back,y));
    return mat3(cross(y,z),y,z);
}

// The right glove comes up alongside the temple sensor. A two-link reach
// preserves arm lengths through the entire blend, including when crouching.
void scanPose(Pose skin,const BindPose& bind,int i,float side,float lift) {
    const vec3 shoulder=xyz(bind[i]),elbow=xyz(bind[i+1]),wrist=xyz(bind[i+2]);
    const vec3 root=point(skin[i-1],shoulder);
    const vec3 natural=point(skin[i+1],wrist);
    const bool high=side>0;
    const auto target=high?point(skin[4],{.123f,1.49f,-.216f}):
                           point(skin[2],{-.121f,1.157f,-.246f});
    const vec3 goal=mix(natural,target,lift)+vec3(0,0,-.143f*std::sin(lift*3.14159265f));
    const auto along=normalize(goal-root);
    const float a=distance(shoulder,elbow),b=distance(elbow,wrist);
    const float length=std::clamp(distance(goal,root),std::abs(a-b)+.0001f,a+b-.0001f);
    const float planar=(a*a-b*b+length*length)/(2*length);
    const float bend=std::sqrt(std::max(.0f,a*a-planar*planar));
    const auto normal=point(skin[i],elbow)-root;
    const vec3 pole=mix(normal,vec3(side*(high?.15f:.24f),-.335f,high?-.127f:.16f),lift);
    const auto hinge=root+along*planar+normalize(pole-dot(pole,along)*along)*bend;
    const auto end=root+along*length;
    const mat3 neutral=transpose(mat3(skin[i+1]))*mat3(skin[i+2]);
    // Share one hinge between the sleeve and the forearm. A shortest
    // rotation per link can twist the two cuffs in opposite directions.
    const auto axis=normalize(cross(hinge-root,end-hinge));
    const auto rest=normalize(cross(elbow-shoulder,wrist-elbow));
    auto orient=[&](vec3 base,vec3 tip,vec3 to,vec3 tipTo,int bone) {
        const auto previous=skin[bone];
        const auto basePose=alignBone(point(previous,base),point(previous,tip),to,tipTo)*previous;
        const auto frame=handBasis(tipTo-to,axis)*transpose(handBasis(tip-base,rest));
        const auto rotation=slerp(quat_cast(basePose),quat_cast(frame),smoothstep(.0f,.34f,lift));
        skin[bone]=move(to)*mat4_cast(rotation)*move(-base);
    };
    orient(shoulder,elbow,root,hinge,i);
    orient(elbow,wrist,hinge,end,i+1);
    const vec3 finger(.217f*side,.709f,-.095f);
    const auto final=high?point(skin[4],{.068f,1.635f,-.110f}):
                          point(skin[2],{.065f,1.125f,-.245f});
    const auto back=high?mat3(skin[4])*vec3(1,0,0):mat3(skin[2])*vec3(.0f,.08f,-1.f);
    const auto hand=handBasis(final-end,back)*transpose(handBasis(finger-wrist,{side,0,0}));
    const auto q=slerp(quat_cast(mat3(skin[i+1])*neutral),quat_cast(hand),lift);
    skin[i+2]=move(end)*mat4_cast(q)*move(-wrist);
}

// Bring a wrist to a world-anchored task. Preserve the authored arm roll on
// both sides of the blend and solve the elbow at the true segment lengths.
enum class Palm { Free, Approach, Planted, Gear, Carry, LowCarry };
void taskPose(Pose skin,const BindPose& bind,int i,float side,bool alien,float amount,
              vec3 desired,vec3 direction,Palm mode=Palm::Free,float roll=0) {
    const bool plant=mode!=Palm::Free;
    const bool carry=mode==Palm::Carry||mode==Palm::LowCarry;
    const bool gear=mode==Palm::Gear||carry;
    if(amount<.0001f)return;
    const vec3 shoulder=xyz(bind[i]),elbow=xyz(bind[i+1]),wrist=xyz(bind[i+2]);
    const vec3 root=point(skin[i-1],shoulder);
    const vec3 oldHinge=point(skin[i],elbow),oldTip=point(skin[i+1],wrist);
    const vec3 goal=plant?desired:mix(oldTip,desired,amount);
    const float a=distance(shoulder,elbow),b=distance(elbow,wrist);
    const vec3 along=distance(goal,root)>.0001f?normalize(goal-root):normalize(oldTip-root);
    float d=std::clamp(distance(goal,root),std::abs(a-b)+.002f,a+b-.001f);
    // Ease the last part of the extension. Hitting a straight elbow at
    // full speed makes the hinge snap even along a smooth wrist path.
    // The zone vanishes at full contact so both palms stay on the lid.
    if(mode==Palm::Planted || (mode==Palm::Approach&&!alien)) {
        const float zone=(alien?.058f:mode==Palm::Approach?.032f:.24f)*4*amount*(1-amount);
        const float remaining=(a+b-.001f)-distance(goal,root);
        if(zone>.0001f&&remaining<zone)d=a+b-.001f-zone*std::exp(remaining/zone-1);
    }
    const float u=(a*a-b*b+d*d)/(2*d);
    vec3 pole=mix(oldHinge-root,vec3(side*.38f,-.37f,.16f),amount);
    if(plant) {
        // Carry the hinge around with the rising wrist. A fixed pole
        // flips if the hand goes past it on the near side of a corner.
        const auto rest=normalize(vec3(side*3.24f,.58f,-1));
        // The longer reach into a vault rotates the arm through a
        // quarter turn. Let the elbow follow the wrist on approach.
        const bool climb=mode==Palm::Approach||mode==Palm::Planted;
        const auto back=vec3(side,climb?.11f:.235f,0);
        const auto tangent=normalize(back-dot(back,rest)*rest);
        const float cosine=dot(rest,along);
        const auto swing=cosine<-.99999f?angleAxis(3.14159265f,tangent):
            normalize(quat(1.f+cosine,cross(rest,along)));
        const float duration=mode==Palm::Approach?(alien?.72f:.56f):mode==Palm::Planted?.245f:.551f;
        const float guide=glm::smoothstep(0.f,duration,amount);
        const auto hinge=angleAxis(side*(climb?1.47f-(alien?1.08f:.81f)*glm::smoothstep(.39f,1.f,amount):1.70f)*guide*amount,along)*swing*tangent;
        // A low hand passes close to the hip. Keep the elbow outside
        // the ribcage and let it trail the wrist on the backswing.
        const vec3 lowPole{side*.231f,-.51f,.368f};
        pole=mix(oldHinge-root,mode==Palm::LowCarry?lowPole:hinge,guide);
    }
    vec3 across=pole-dot(pole,along)*along;
    if(length(across)<.00001f)across=perpendicular(along);
    const vec3 joint=root+along*u+normalize(across)*std::sqrt(std::max(0.f,a*a-u*u));
    const vec3 end=root+d*along;
    skin[i]=alignBone(root,oldHinge,root,joint)*skin[i];
    skin[i+1]=alignBone(oldHinge,oldTip,joint,end)*skin[i+1];
    // Reference the ends of the actual fingers in the exported hand.
    const vec3 finger=alien?vec3(.344f*side,.370f,-.130f):
        vec3(.217f*side,.709f,-.095f);
    if(plant) {
        // Hold the palm against the surface while the elbow moves behind it.
        // The four knuckles on a shell hand run diagonally across the
        // wrist. Align the actual support plane, independent of nail curl.
        auto rest=handBasis(finger-wrist,{side,0,0});
        if(carry)rest=handBasis({0,-1,0},gear::gloveBack(side));
        else if(!gear) {
            const auto normal=alien?vec3(side*.7823f,.0222f,-.6225f):vec3(side,-.104f,.018f);
            const auto line=alien?vec3(-.106f*side,-1,-.151f):vec3(0,-1,-.219f);
            rest=handBasis(line-normal*(dot(normal,line)/dot(normal,normal)),normal);
        }
        const auto press=handBasis(direction,{side*std::sin(roll),std::cos(roll),0})*transpose(rest);
        // Turn as the arm rises. Easing both the reach and the rotation
        // concentrated most of the fingertip travel in a few frames.
        const float turnIn=mode==Palm::Approach?amount+(alien?.081f:.04f)*amount*(1-amount):glm::smoothstep(.02f,gear?.936f:.866f,amount);
        const auto q=slerp(quat_cast(mat3(skin[i+2])),quat_cast(press),turnIn);
        skin[i+2]=move(end)*mat4_cast(q)*move(-wrist);
        // Start from the palm and carry its roll back to the elbow.
        // This keeps the blended wrist from collapsing as the hand turns.
        const auto back=alignBone(end,point(skin[i+2],elbow),end,joint)*skin[i+2];
        const auto forearm=slerp(quat_cast(skin[i+1]),quat_cast(back),glm::smoothstep(.0f,gear?.597f:.217f,amount));
        skin[i+1]=move(joint)*mat4_cast(forearm)*move(-elbow);
        const float flexion=gear?1.71f:1.47f;
        const float bend=2*std::acos(std::min(1.f,std::abs(dot(q,forearm))));
        if(bend>flexion)skin[i+2]=move(end)*mat4_cast(slerp(forearm,q,flexion/bend))*move(-wrist);
        return;
    }
    const auto hand=point(skin[i+2],finger);
    const auto turn=quat_cast(alignBone(oldTip,hand,end,end+direction));
    skin[i+2]=move(end)*mat4_cast(slerp(quat(1.f,0,0,0),turn,amount))*move(-oldTip)*skin[i+2];
}

vec3 bodyPoint(const Hunter& player,vec3 world,float yaw,float forwardOffset) {
    const auto d=world-xyz(bodyOrigin(player));
    const float c=std::cos(yaw),s=std::sin(yaw);
    return {c*d.x+s*d.z,d.y,-s*d.x+c*d.z-forwardOffset};
}

// Intersect the approach with the actual landing face. At a corner the
// outside hand needs to come inboard, even if both feet fit at the end.
struct VaultHold {
    float lip{.492f};
    vec3 hand[2]{};
    vec3 outward{0,0,1};
};
VaultHold vaultHold(const World& world,const Hunter& p) {
    const auto a=xyz(p.vaultFrom),b=xyz(p.vaultTo);
    const auto dir=normalize(vec3(b.x-a.x,0,b.z-a.z));
    const vec3 right{-dir.z,0,dir.x};
    const bool alien=p.role==Role::Alien;
    VaultHold hold;
    for(const auto& box:world.solids) {
        if(box.shape!=Shape::Solid || std::abs(box.hi.y-b.y)>.001f ||
           b.x<box.lo.x||b.x>box.hi.x||b.z<box.lo.z||b.z>box.hi.z)continue;
        float dist=0;
        if(std::abs(dir.x)>.0001f)
            dist=std::max(dist,((dir.x>0?box.lo.x:box.hi.x)-a.x)/dir.x);
        if(std::abs(dir.z)>.0001f)
            dist=std::max(dist,((dir.z>0?box.lo.z:box.hi.z)-a.z)/dir.z);
        hold.lip=dist;
        const auto entry=a+dir*dist;
        const bool eastWest=std::min(std::abs(entry.x-box.lo.x),std::abs(entry.x-box.hi.x))<.00011f;
        const auto normal=eastWest?vec3(-std::copysign(1.f,dir.x),0,0):
                                    vec3(0,0,-std::copysign(1.f,dir.z));
        hold.outward={dot(right,normal),0,-dot(dir,normal)};
        const float span=alien?.289f:.169f;
        // Plant just past the near edge when starting flush with a box.
        // A fixed reach sends the far hand across the lid on a diagonal.
        const float anchor=std::min(alien?.731f:.558f,dist+(alien?.077f:.14f));
        const float margin=alien?.128f:.066f;
        for(int i=0;i<2;++i) {
            auto at=a+dir*(anchor+span)+right*((i?1.f:-1.f)*(alien?.278f:.214f));
            at.x=std::clamp(at.x,box.lo.x+margin,box.hi.x-margin);
            at.z=std::clamp(at.z,box.lo.z+margin,box.hi.z-margin);
            auto wrist=at-a-dir*span;
            // On a diagonal, the inside wrist reaches the face first.
            // Stop it at the actual rim, before the larger plates sweep
            // through the lid. The palm and fingers continue onto the top.
            if(alien)wrist+=normal*std::max(0.f,.018f-dot(a+wrist-entry,normal));
            hold.hand[i]={dot(right,wrist),alien?.045f:.027f,-dot(dir,wrist)};
        }
        return hold;
    }
    return hold;
}

// Jacket section in chest space, measured at the shoulder straps. Project
// the approach onto the oval from either side instead of choosing a front
// or back target. This follows the actual crouch, turn, lean and recoil.
vec3 shoulderPoint(const mat4& chest,vec3 attacker,float side) {
    const vec3 center{0,1.393f,-.014f};
    // Project at shoulder height. The vector to a foot can line up with
    // the spine of a turning crouched player and flip the selected side.
    auto approach=attacker-point(chest,center);
    approach.y=0;
    const auto local=transpose(mat3(chest))*approach;
    const auto toward=length(vec2(local.x,local.z))>.0001f?
        normalize(vec2(local.x,local.z)):vec2(0,-1);
    const vec2 arc=.798f*toward+.603f*side*vec2(toward.y,-toward.x);
    return point(chest,center+vec3(.211f*arc.x,0,.131f*arc.y));
}

void pose(Pose skin,const BindPose& bind,const PoseFrame& v,bool own,const World& world,
          const mat4* chest=nullptr) {
    const int index=own?v.seat:1-v.seat;
    const auto& p=v.match.players[index];
    const bool alien=p.role==Role::Alien;
    const float time=v.seconds;
    const float stride=own?v.localStride:v.stride;
    const auto gait=v.gait[index].active?v.gait[index]:planStride(v,index,bind,world);
    const bool tagged=(v.match.outcome==Outcome::Focus||v.match.outcome==Outcome::Contact)&&
                      v.match.winner==1-index;
    const auto stagger=motion::sample(motion::stagger,tagged?v.finishAge:0.f);
    // Keep the authoritative body and the first-person eye stationary.
    // Use the existing grounded leg solver to take the weight at the end.
    const float collapse=stagger.a*(p.grounded&&!p.vault?1.f:0.f);
    float kneel=0;
    if(!alien && collapse>0) {
        // Make space behind the struck shoulder for the trailing boot.
        // A step, drop, or wall keeps both feet at the original support.
        const float c=std::cos(p.yaw),s=std::sin(p.yaw);
        const auto heel=Vec3{p.feet.x+c*.18f*v.contactSide-s*.609f,
                             p.feet.y,p.feet.z+s*.18f*v.contactSide+c*.609f};
        auto start=p.feet,finish=heel;
        start.y+=.146f;finish.y+=.146f;
        if(std::abs(supportOffset(world,v.match,heel))<.037f &&
           lineOfSight(world,v.match,start,finish))kneel=glm::smoothstep(.197f,.66f,v.finishAge);
    }
    const float low=std::lerp(gait.low,alien?1.f:std::lerp(std::max(.604f,gait.low),.816f,kneel),collapse);
    const float aim=(own?v.localAim:v.remoteAim)*(1-stagger.b);
    const auto& drive=gait.drive;
    const float run=drive.run*(1.f-.66f*low);
    const float moving=drive.moving,lateral=drive.lateral,lead=drive.lead;
    const float strafe=std::abs(lateral);
    const float jump=drive.jump;
    const float climbTime=p.vault?1.f-float(p.vault)/vaultTicks:0.f;
    const auto brace=motion::sample(motion::vault,climbTime);
    const auto hold=p.vault?vaultHold(world,p):VaultHold{};
    const float lip=hold.lip;
    const float shift=own&&!v.observer?bodyShift(p,low):0.f;
    const auto root=xyz(bodyOrigin(p));
    const float advanced=p.vault?std::hypot(root.x-p.vaultFrom.x,root.z-p.vaultFrom.z):0.f;
    const float push=sidestepping(p)?std::sin(3.14159f*float(sidestepCycle-p.burst)/sidestepTicks):0.f;
    const float veilTime=veilCycle*dt-v.hands[index].veilFor;
    const float surge=glm::smoothstep(0.f,.159f,veilTime)*
                      (1-glm::smoothstep(veilDuration*dt-.15f,veilDuration*dt,veilTime));
    const float breathe=std::sin(time*(alien?2.01f:2.91f));
    const auto& gear=v.hands[index];
    const auto take=motion::sample(motion::pickup,1-gear.collect);
    const auto place=motion::sample(motion::unfold,1-gear.place);
    const auto deposit=motion::sample(motion::setDown,1-gear.drop);
    const motion::Channels task{std::max({take.a,place.a,deposit.a}),
                                std::max({take.b,place.b,deposit.b}),take.c+place.c+deposit.c};
    const auto follow=motion::sample(motion::finish,v.finishAge);
    // A short weight transfer confirms a landed hit without moving the
    // local camera or changing the authoritative collision capsule.
    const float flinch=tagged?follow.b:v.match.wild&&!p.vault?.64f*gait.reaction:0.f;
    const auto reform=motion::sample(motion::reform,escapeWindow*dt-gear.protectedFor);
    const auto pulse=motion::sample(motion::veil,alien?veilTime:.0f);
    const auto pursuit=motion::sample(motion::intercept,alien&&!p.escape?v.contactReach:0.f);
    const float tag=pursuit.a;
    // Let the shoulder follow an empty swipe. The return hand balances
    // the momentum while the feet and the player's camera stay in place.
    const float stroke=1.f-gear.swipeFor/(swipeTicks*dt);
    const float free=alien && !p.vault && !p.escape && !tagged?
        (1-glm::smoothstep(.0f,.63f,v.contactReach))*(1-pulse.a)*(1-task.a):0.f;
    const float cut=free*glm::smoothstep(.086f,.496f,stroke)*(1-glm::smoothstep(.52f,.968f,stroke));
    const float gather=free*glm::smoothstep(.0f,.256f,stroke)*(1-glm::smoothstep(.282f,.639f,stroke));
    // Flinch towards a visible reaching arm. A rear approach must not
    // silently warn the player. No camera or movement input is taken over.
    const auto gap=xyz(bodyOrigin(v.match.players[1-index]))-root;
    const float facing=gap.x*std::sin(p.yaw)-gap.z*std::cos(p.yaw);
    const float guard=std::max(gait.guard,alien?0.f:glm::smoothstep(.09f,.58f,facing)*flinch*.93f);
    const auto protect=motion::sample(motion::protect,guard);
    const auto carry=motion::sample(motion::weight,glm::fract(stride/6.2831853f+.19f));
    const float sway=std::cos(stride)*moving;
    const float pick=task.b*(1-low);
    // Rest principally on one foot. The pelvis settles over it while the
    // free shoulder and the head balance the weight in opposite directions.
    const float quiet=(1-moving)*(1-low)*(1-aim)*(1-std::max({pursuit.b,protect.b,task.b,flinch}));
    const float idle=quiet*drive.rest*(1-stagger.a);
    // Ease the weight across the soles and hold it there for a breath.
    // The clavicles counter the loaded hip while the boots stay planted.
    const float drift=std::sin((alien?.768f:.832f)*time+.57f*std::sin(.512f*time)+.74f);
    const float loaded=glm::smoothstep(-.86f,.79f,drift);
    const float poise=idle*(alien?-.91f:1.f)*(.42f+.71f*loaded);
    const float settle=std::sin(time*(alien?1.27f:1.68f)+.8f);
    const float tuck=gait.tuck;
    const float braceWeight=glm::smoothstep(.0f,.28f,climbTime)*(1-glm::smoothstep(.465f,.78f,climbTime));
    const float fold=p.vault?(1.f-glm::smoothstep(1.01f,1.41f,p.vaultTo.y-p.vaultFrom.y))*
        braceWeight:0.f;
    const float crouch=(alien?.083f:.209f)*fold+(alien?.392f:.456f)*low-(alien?.074f:.119f)*tuck+(alien?.021f:.005f)+.026f*run+carry.a*moving+idle*(alien?.068f:.013f)
        +.013f*aim+(own?.046f*v.landing:0.f)+.193f*pick+(.043f-.02f*low)*flinch+.142f*brace.b+.084f*push+
        (.031f*pursuit.b+.027f*protect.b)*(1.f-low)+collapse*(alien?.019f:.034f);
    // Keep the loaded knee planted as breathing and recoil move the trunk.
    const float lift=.0038f*breathe;
    const float drop=std::lerp(crouch,.448f+lift,kneel*glm::smoothstep(.36f,.696f,v.finishAge));
    // Turn into a diagonal edge and keep the weight back while the hands
    // come up. Transfer it over the wrists once both palms are down.
    const float climbLean=(.41f+.316f*glm::smoothstep(.146f,.323f,climbTime))*brace.b;
    const float load=glm::smoothstep(.0f,.122f,climbTime)*(1-glm::smoothstep(.176f,alien?.358f:.332f,climbTime));
    const auto backStep=hold.outward*((alien?.266f:.10f)*load);
    // Push up through the palms before committing the pelvis to the top.
    // The collision body, first-person camera and duration stay on their
    // original paths. Resolve clearance normal to the actual entry face.
    const vec3 lipPoint{0,p.vaultTo.y-root.y,advanced-shift-lip};
    auto vaultCarry=vec3(0);
    if(p.vault) {
        const float climb=glm::smoothstep(.266f,.579f,climbTime)*(1.f-glm::smoothstep(.63f,.91f,climbTime));
        const float high=glm::smoothstep(1.f,1.73f,p.vaultTo.y-p.vaultFrom.y);
        const float clear=glm::smoothstep(.118f,.38f,climbTime)*(1.f-glm::smoothstep(.475f,.75f,climbTime));
        const float space=dot(backStep-lipPoint,hold.outward);
        // Kestrel needs extra boot clearance against a low corner. Wait
        // for the push so both gloves stay within reach of the edge.
        const float pushOff=alien?0.f:glm::smoothstep(.421f,.508f,climbTime);
        vaultCarry=hold.outward*(clear*std::max(0.f,.43f+.047f*pushOff-space));
        vaultCarry.y=climb*(.111f+.232f*high+.044f*(1-high)*pushOff);
    }
    // Delay the jump until the pushing leg has driven off the floor.
    if(p.vault) {
        const float wind=glm::smoothstep(0.f,.184f,climbTime);
        const float rise=1.f-glm::smoothstep(.184f,.36f,climbTime);
        vaultCarry.y-=wind*rise*(alien?.115f:.086f);
    }
    const float lean=.047f+.118f*cut-.057f*gather+.301f*fold+(alien?0.f:.099f)*braceWeight+.257f*run*std::lerp(.58f,1.f,lead)+idle*(alien?.237f:.037f)+.155f*surge+.61f*low+.22f*tuck+.082f*aim+
        .501f*task.b+.193f*pursuit.b+.064f*protect.b-.268f*flinch+climbLean+stagger.b*(alien?.352f:.073f)-.449f*kneel;
    const float recoil=tagged?follow.c:.66f*flinch;
    const float align=p.vault?.63f*std::atan2(hold.outward.x,hold.outward.z)*
        glm::smoothstep(0.f,.128f,climbTime)*(1.f-glm::smoothstep(.167f,.325f,climbTime)):0.f;
    const float turn=align+task.c+.249f*cut-.186f*gather+.208f*poise+v.contactSide*(.236f*pursuit.b-.183f*protect.c+
                     (alien?.142f:.238f)*flinch-.276f*stagger.b);
    auto pivot=[&](int n){return xyz(bind[n]);};
    // Transfer weight over the lead toes and raise the trailing hock.
    // Avoid a forward slide through a nearby opponent.
    const float press=pursuit.b*(1-.55f*low)*(p.grounded?1.f:0.f);
    const float plant=alien?gait.load:0.f;
    skin[0]=move(backStep+vaultCarry+vec3{.021f*sway+.033f*press*v.contactSide+.042f*plant*gait.lead+.048f*poise-(.081f-.073f*kneel)*collapse*v.contactSide,
                  -drop+lift-.019f*press-.036f*plant,
                  (alien?.084f:.145f-.061f*kneel)*low+.063f*recoil-.075f*press-.065f*plant+(alien?.053f:.19f-.115f*kneel)*collapse})*
        spin(pivot(0),{-.08f*low,carry.b*moving-.1f*poise,.032f*sway+.049f*poise});
    skin[1]=skin[0]*spin(pivot(1),{-.44f*lean,-carry.b*moving+.38f*turn+.1f*poise,-.045f*poise-.091f*lateral});
    skin[2]=skin[1]*spin(pivot(2),{-.56f*lean+.012f*breathe,carry.c*moving+.62f*turn,-.042f*sway-.081f*flinch-.041f*poise-.15f*stagger.b*v.contactSide});
    float gazeLift=0;
    if(p.vault) {
        // Follow the planted hands with the chest without stretching the spine.
        const auto waist=point(skin[0],pivot(1));
        const auto neck=point(skin[2],pivot(3));
        const auto leanOver=alignBone(waist,neck,waist,neck-vaultCarry*brace.a);
        skin[1]=leanOver*skin[1];
        skin[2]=leanOver*skin[2];
        const auto forward=mat3(leanOver)*vec3(0,0,-1);
        gazeLift=.67f*std::asin(std::clamp(-forward.y,-1.f,1.f));
    }
    // Keep the hands clear of the coat and let a resting hunter balance
    // the head against the loaded hip. The eyes track in head space.
    const float listen=alien?(.067f*settle-.046f*breathe)*idle:0.f;
    // Short glances, with time to look between them. These use no rival
    // information and yield to the player's aim and the posed portraits.
    const float glanceTime=std::sin(.946f*time+.51f*std::sin(1.17f*time));
    const float scan=(v.glance==0?1.f:0.f)*idle*(
        glm::smoothstep(.56f,.918f,glanceTime)-.74f*glm::smoothstep(.43f,.941f,-glanceTime));
    const float glance=own?0.f:v.glance*(1-stagger.b);
    skin[3]=skin[2]*spin(pivot(3),{.54f*lean+.52f*gazeLift+.31f*p.pitch*(1-stagger.b)-(alien?.49f:.54f)*stagger.b,-.54f*turn-.53f*carry.c*moving+.37f*glance+.042f*scan,0});
    skin[4]=skin[3]*spin(pivot(4),{.43f*lean+.48f*gazeLift+.42f*p.pitch*(1-stagger.b)+.239f*flinch-.474f*stagger.b-(alien?0.f:.069f)*(1.f-aim),
        -.036f*std::sin(.93f*time)-.26f*turn-.29f*carry.c*moving+.63f*glance+(alien?.134f:.076f)*scan,.017f*breathe+.108f*flinch-.069f*glance+.036f*poise+.067f*lateral+listen});
    FootPlacement feet[2];
    float hipAdjust=0;
    for(int s=0;s<2;++s) {
        const float side=s?1.f:-1.f;
        const int thigh=s?17:13;
        const auto ankleRest=pivot(thigh+2),toeRest=pivot(thigh+3);
        const vec3 soleRest{toeRest.x,0,alien?-.098f:-.052f};
        auto [sole,toePitch,roll,phase]=gait.feet[s];
        if(press>0 && !gait.lead && side!=v.contactSide)roll+=.151f*press;
        sole.y+=jump*(.122f+.048f*side);
        if(side==v.contactSide && kneel>0) {
            const float liftBoot=std::sin(kneel*3.14159265f);
            sole.x=std::lerp(sole.x,side*.171f,kneel);
            sole.z=std::lerp(sole.z,.46f,kneel);
            sole.y+=.095f*liftBoot+.118f*kneel;
            toePitch=std::lerp(toePitch,-1.09f,kneel);
            roll=std::lerp(roll,-1.16f,kneel);
        }
        if(p.vault) {
            // Sweep both feet behind the hips. Lead with one knee, then
            // lower the whole foot onto the landing before loading it.
            const auto hip=point(skin[0],pivot(thigh));
            const float gather=glm::smoothstep(s?.106f:.228f,s?.351f:.422f,climbTime);
            const auto ground=p.vaultFrom.y-root.y;
            const float rollUp=glm::smoothstep(.061f,.256f,climbTime);
            toePitch-=(alien?.32f:.56f)*rollUp;
            roll+=rollUp*(alien?.31f:-.51f);
            const float tuck=glm::smoothstep(s?.231f:.374f,s?.531f:.661f,climbTime);
            const float cross=glm::smoothstep(s?.496f:.578f,s?.766f:.934f,climbTime);
            const float release=glm::smoothstep(s?.671f:.759f,s?.842f:.98f,climbTime);
            const float lead=glm::smoothstep(.413f,s?.658f:.793f,climbTime);
            const float distance=std::hypot(p.vaultTo.x-p.vaultFrom.x,p.vaultTo.z-p.vaultFrom.z);
            const vec3 landing{sole.x,lipPoint.y+.006f,advanced-shift-distance+sole.z+side*(alien?.144f:.108f)};
            const float pitch=(alien?-.83f:-.94f)*gather*(1-cross);
            toePitch=std::lerp(toePitch,pitch,gather);
            roll=alien?std::lerp(roll,(.279f+.431f*tuck)*(1-cross),gather):toePitch;
            const float offset=alien?.187f:.14f;
            auto sweep=hip+vec3(side*(.098f+.114f*tuck),-.735f+.315f*tuck,alien?.02f+.026f*tuck:.136f+.146f*tuck);
            const float space=dot(sweep-lipPoint,hold.outward);
            sweep+=hold.outward*std::max(0.f,offset+.13f-space);
            const float rise=std::max(0.f,landing.y+.156f-sweep.y);
            sweep.y+=std::min(rise*lead,std::max(.0f,hip.y-.33f-sweep.y));
            auto across=landing;
            across.y+=.132f*(1.f-release);
            const float pass=glm::smoothstep(s?.556f:.601f,s?.822f:.834f,climbTime);
            across.z=std::lerp(std::max(lipPoint.z-(s?.37f:.311f),landing.z),landing.z,pass);
            sole=mix(sole+vec3(0,ground,advanced),mix(sweep,across,cross),gather);
            sole.y=std::max(ground+offset*std::abs(std::sin(toePitch)),sole.y+offset*std::abs(std::sin(pitch))*.41f);
            // A long toe on the near side can touch a corner at takeoff.
            const float minimum=(alien?.194f:.073f)*(1-glm::smoothstep(.23f,.441f,climbTime));
            sole+=hold.outward*std::max(0.f,minimum-dot(sole-lipPoint,hold.outward))*(1-glm::smoothstep(.321f,.445f,climbTime));
        }
        auto& goal=feet[s];
        if(gait.onSoil&&world.land)goal.bank=plantOnBank(*world.land,p,sole,toePitch,roll);
        goal.toe=sole+rollFoot(toeRest-soleRest,toePitch,goal.bank);
        const auto metatarsal=ankleRest-toeRest;
        if(alien && (p.grounded||p.vault)) {
            // Keep the hock below the pelvis while clearing a high tread.
            // Otherwise the knee can travel through a near-folded singularity.
            const float height=point(skin[0],pivot(thigh)).y-goal.toe.y-(.279f-.294f*low);
            const float angle=std::atan2(metatarsal.y,metatarsal.z)-
                std::asin(std::clamp(height/std::hypot(metatarsal.y,metatarsal.z),-.33f,1.f));
            roll=std::max(roll,angle);
        }
        goal.hock=roll;
        goal.ankle=goal.toe+rollFoot(metatarsal,roll,goal.bank);
        goal.pitch=toePitch;
        if(p.grounded) {
            const float reach=distance(pivot(thigh),pivot(thigh+1))+distance(pivot(thigh+1),ankleRest);
            const auto d=point(skin[0],pivot(thigh))-goal.ankle;
            float free=std::sqrt(std::max(.02f,reach*reach-.007f-d.x*d.x-d.z*d.z));
            hipAdjust=std::max(hipAdjust,d.y-free);
        }
    }
    if(hipAdjust>0.f) {
        auto settle=move({0,-std::min(gait.onSoil?.268f:.224f,hipAdjust),0});
        for(int i=0;i<5;++i)skin[i]=settle*skin[i];
    }
    for(int s=0;s<2;++s) {
        const float side=s?1.f:-1.f,phase=gait.feet[s].phase;
        const int arm=s?9:5,thigh=s?17:13;
        // Keep human kneecaps over the toes as weight settles. A vault
        // and Mantle's longer, folded lower legs need more side clearance.
        const float bend=std::max(alien?low:.16f*low,brace.c);
        leg(skin,bind,thigh,feet[s],side,bend*(side==v.contactSide?1-kneel:1.f));
        // Arms move past the hips in counterphase. At a sprint, anticipate
        // the opposite heel strike without copying the foot's abrupt landing.
        const float wave=side*std::cos(stride+1.016f)*moving;
        const float momentum=std::lerp(-phase,wave,.51f+.392f*run);
        // Mantle has a much longer forearm. Keep the forward arc short
        // at a sprint so the fingertips describe a continuous swing.
        const float swing=(.217f+(alien?.21f:.602f)*run)*momentum*lead;
        const float hang=idle*(-.059f+side*.043f+.018f*breathe+.021f*side*settle);
        const float reach=pulse.a*(s?.59f:.83f);
        const float operate=s?task.a:place.a;
        const float extend=std::max(tag*(side==v.contactSide?.23f:.33f),operate*(s?.45f:.20f));
        const float retreat=std::max(0.f,-lead);
        const float balance=(alien?.267f:.053f)*strafe+(alien?.098f:.048f)*retreat;
        const float windup=side*lateral*(.143f+.072f*momentum);
        const float raised=balance+windup+(own&&!v.observer?.134f:.017f)*run+(alien?.229f:.397f+.082f*side)*low+.08f*jump+.41f*flinch;
        const float elbow=(alien?.067f:-.055f)+(.16f+.11f*momentum*lead)*moving+balance+
                          idle*(alien?(s?.318f:.116f):(s?.36f:.72f))+(.052f*settle)*idle;
        // Mantle's knuckles pass beside the knee even on a shallow diagonal.
        const float room=alien?.178f*glm::smoothstep(.0f,.492f,strafe):.042f*strafe;
        const float abduction=(alien?.044f:.113f)+(alien?.096f:.072f)*run+(alien?.277f:.272f)*low+
                              .283f*pulse.c+idle*(alien?.038f:(s?-.028f:-.036f))+room+(alien?.163f:.082f)*retreat*low;
        const bool leading=side==(alien?v.contactSide:-v.contactSide);
        const float protract=leading?(alien?pursuit.b:protect.b):0.f;
        skin[arm]=skin[2]*spin(pivot(arm),{.03f,.052f*phase+side*.164f*protract,
                                          side*(.036f+.159f*protract)});
        skin[arm+1]=skin[arm]*spin(pivot(arm+1),{
            (swing+raised+hang+lean*.58f+reach*.64f-(alien?.057f:.106f)*(1.f-moving))*(1.f-extend)+(1.52f+.37f*lean)*extend,
            side*(.19f*extend-(alien?.09f:.264f)*low),side*abduction*(1.f-extend)});
        skin[arm+2]=skin[arm+1]*spin(pivot(arm+2),{
            (elbow+(alien?.448f:.795f)*run+(alien?.545f:1.102f-.193f*run)*low+reach*.24f)*(1.f-extend)+.18f*extend,
            side*(.087f+.42f*pulse.b+idle*(alien?.106f:(s?.143f:.223f))),-side*((alien?.044f:.061f)+.074f*run-.011f*idle)});
        skin[arm+3]=skin[arm+2]*spin(pivot(arm+3),{
            -.11f+.113f*run+.032f*breathe+.12f*extend,side*(.13f+.91f*extend+(alien?.183f:s?.15f:.294f)*idle),side*.09f*run});
        if(idle>.0001f) {
            // The belt hand turns inward while the other arm hangs a
            // little straighter. Mantle carries one long hand out in front
            // of the knee, with the palm folded down towards the water.
            if(!alien&&!s) {
                const auto belt=point(skin[1],{-.168f,1.117f+.005f*settle,-.121f});
                const auto rest=mat3(skin[1])*vec3(.158f,-.066f+.009f*settle,-.019f);
                taskPose(skin,bind,arm+1,side,false,idle,belt,rest);
            } else if(alien&&!s) {
                const auto wrist=point(skin[1],{-.39f,.897f+.026f*settle,-.375f-.043f*loaded});
                taskPose(skin,bind,arm+1,side,true,idle,wrist,{.149f,-.22f,-.123f});
            }
        }
        const bool instrument=v.match.wild&&!alien;
        if(instrument) {
            const float amount=gear::carryWeight(v,index);
            const auto pose=gear::orreryPose(v,index);
            // Solve the far hand first. Follow the reachable result so
            // steep looks do not slide either wrist off the frame.
            const auto home=s?point(skin[8],pivot(8))-pose.offset(-.146f,.026f,.215f):
                              gear::orrerySupport(v,index,pose,low,shift);
            const auto fingers=s?pose.offset(-.066f,.055f,.09f):pose.offset(.104f,.062f,.071f);
            const auto natural=point(skin[arm+2],pivot(arm+3));
            taskPose(skin,bind,arm+1,side,false,amount,mix(natural,home,amount),
                     fingers,Palm::Gear,s?.607f:1.159f);
        } else if(!alien && aim>.0001f)
            scanPose(skin,bind,arm+1,side,glm::smoothstep(.0f,1.f,aim)*(1-task.a));
        // On the station keep one glove free for the temple sensor.
        if(!instrument && (alien||!s)) {
            const float steady=gear::carryWeight(v,index)*gait.armRoom;
            float roll=.213f;
            vec3 home,ray;
            const bool lowCarry=alien&&(!own||v.observer);
            if(lowCarry) {
                // Carry the weight near the hips. The forward wrist follows
                // the opposite leg, with the other elbow behind the ribs.
                const float pitch=std::clamp(p.pitch,-.92f,.86f);
                const float pass=momentum*lead;
                const float ahead=(s?.353f:.485f)+(.11f+.121f*run)*pass;
                const float y=(s?.919f:1.023f)-.397f*low+.017f*breathe+.012f*side*settle;
                home={side*(.377f+.098f*low+.033f*strafe),y+.10f*run+.082f*pass+.166f*pitch,
                      -ahead-.19f*low-.055f*run};
                ray=angleAxis(.322f+.37f*pitch+.158f*pass,vec3(1,0,0))*normalize(vec3(-.106f*side,-1.45f,-1.f));
                roll=2.031f-.087f*pass;
            } else if(alien) {
                // Roll the wrist so the thumb sits above the fingers. Lift
                // both arms with the gaze, pivoting from the shoulder line.
                const float pitch=std::clamp(p.pitch,-1.14f,1.055f);
                const float lift=std::sin(pitch),along=std::cos(pitch);
                const float level=std::lerp(low,v.localLow,.76f);
                const float dropHand=(s?.195f:.207f)+.018f*run-.011f*momentum-
                    .005f*breathe-.027f*level-.10f*std::max(lift,0.f);
                const float extent=(s?.621f:.642f)+.033f*momentum;
                const float width=.493f+.016f*run-.045f*level-.071f*std::max(lift,0.f);
                const float rise=std::lerp(eyeStanding,eyeLow,level);
                home={side*width,rise+lift*extent-along*dropHand,-lift*dropHand-along*extent-.87f*shift};
                const auto tilt=angleAxis(pitch-.24f*std::min(pitch,0.f),vec3(1,0,0));
                ray=tilt*normalize(vec3(-.083f*side,-1.013f+.053f*momentum,-1.f));
                roll=2.062f;
            } else {
                ray=gear::heading(v,index,side,1.f);
                const float height=1.306f+.119f*aim-.568f*low-.065f*run+.023f*momentum+.006f*breathe+.496f*ray.y;
                const float ahead=.438f+.038f*aim+.032f*momentum+.51f*shift;
                home={side*(.245f+.036f*run),height,-ahead};
            }
            if(alien && s) {
                home+=vec3(.127f*gather-.389f*cut,.081f*gather-.163f*cut,-.057f*gather+.047f*cut);
                ray=normalize(ray+vec3(-.583f*cut,.147f*gather-.153f*cut,0));
                roll+=.341f*gather-.74f*cut;
            } else if(alien) {
                home+=vec3(-.085f*cut,-.087f*cut,.177f*cut);
            }
            const auto natural=point(skin[arm+2],pivot(arm+3));
            // Pick up at the hip with both wrists already rolled outward.
            // Interpolating from hanging arms made the two crests cross on
            // their way up, even though the hands were correctly closed.
            const float presenting=alien?smoothstep(.0f,.39f,steady):steady;
            if(alien && steady<1.f) {
                const auto hip=vec3(.457f*side,.744f-.461f*low,-.247f-.49f*shift);
                home=mix(hip,home,steady*steady*(2.f-steady));
            }
            const auto palm=lowCarry?Palm::LowCarry:alien?Palm::Carry:Palm::Gear;
            taskPose(skin,bind,arm+1,side,alien,presenting,mix(natural,home,presenting),ray,palm,roll);
        }
        // The free hand turns towards a confirmed trace. Keep the other
        // hand free for Kestrel's sensor, or a separate return gesture when
        // the anchor has fired. A vault, transfer or contact takes priority
        // through its existing blend with this pose.
        const float display=instrument?0.f:s?reform.a:v.tracing;
        if(display>.001f) {
            const float slope=std::clamp(p.pitch,-.63f,.42f);
            const float twist=s?reform.b:v.focusLight;
            const float travel=s?reform.c:.0f;
            const bool ward=alien&&!s;
            const float spread=(ward?.352f:(alien?.286f:.229f))+.047f*travel;
            const float height=(ward?1.291f:(alien?1.354f:1.445f))-.574f*low+.391f*slope+.031f*twist;
            const float ahead=(alien?.578f:.479f)+.081f*travel+.38f*shift;
            const vec3 target{side*spread,height,-ahead};
            const vec3 fingers=ward?vec3(.025f,.144f+.071f*slope,-.197f):
                vec3(side*(.108f*travel-.099f),.023f+.122f*slope+.051f*twist,-.192f);
            const float roll=ward?.784f+.396f*twist:(alien?.654f:.29f)*travel-.269f*twist;
            const auto natural=point(skin[arm+2],pivot(arm+3));
            taskPose(skin,bind,arm+1,side,alien,display,mix(natural,target,display),fingers,Palm::Gear,roll);
        }
        if(p.vault) {
            // Lift out of the grip before the forearm returns to its stride.
            // The longer hand needs more clearance, especially on a high lip.
            const float take=std::min(1.f,climbTime/.325f);
            const float lowLip=1.f-glm::smoothstep(1.04f,1.31f,p.vaultTo.y-p.vaultFrom.y);
            const float release=glm::smoothstep(s?.449f-.014f*lowLip:.426f,s?.956f:.93f,climbTime);
            const float amount=take*(1.f-release);
            const vec3 from=point(skin[arm+2],pivot(arm+3))-backStep;
            auto goal=hold.hand[s]+vec3(0,p.vaultTo.y-root.y,advanced-shift);
            if(release>0) {
                goal=mix(from,goal,amount);
                goal+=vec3(side*(alien?.259f:.08f),alien?.29f:.27f,alien?-.181f:-.072f)*(4*release*amount);
            } else {
                // Start the long upward stroke immediately, then roll
                // the fingers over the lip once the palm clears it.
                const float up=std::min(1.f,climbTime/(alien?.233f:.25f));
                const float out=std::lerp(take,glm::smoothstep(.041f,.325f,climbTime),.25f);
                goal=mix(from,goal,vec3(take,up,out));
                const float arc=4.f*take*(1-take);
                goal.y+=(alien?.12f:.106f)*arc;
                goal.y+=(alien?.051f:.064f)*glm::smoothstep(.096f,.19f,climbTime)*(1.f-glm::smoothstep(.21f,.314f,climbTime));
                goal.x+=side*(alien?.067f:.053f)*arc;
                // Keep the advancing fingertips outside the landing face
                // until the wrist crests the lip. Only the hand on the
                // near side of a diagonal entry has to sweep out.
                const float separation=dot(goal-lipPoint,hold.outward);
                const float extent=alien?.375f:.252f;
                const float pullIn=glm::smoothstep(.0f,alien?.147f:.114f,climbTime);
                const float height=glm::smoothstep(1.04f,1.63f,p.vaultTo.y-p.vaultFrom.y);
                const float clear=1.f-glm::smoothstep((alien?.146f:.136f)+.017f*height,.317f+.008f*height,climbTime);
                goal+=hold.outward*(pullIn*clear*std::max(0.f,extent-separation));
                if(alien)goal.z+=.07f*(1.f-glm::smoothstep(.0f,.154f,climbTime));
                // Leave room for the elbow to fold. Glide along the edge
                // so this correction cannot undo the palm clearance.
                const auto shoulder=point(skin[arm],pivot(arm+1));
                const vec3 across=side*vec3(hold.outward.z,0,-hold.outward.x);
                const float space=(alien?.176f:.139f)*glm::smoothstep(.009f,alien?.14f:.153f,climbTime);
                const float away=1-glm::smoothstep(.135f,.325f,climbTime);
                goal+=across*(away*std::max(0.f,space-dot(across,goal-shoulder)));
            }
            const float liftFingers=glm::smoothstep(.123f,.231f,climbTime)*(1.f-glm::smoothstep(.233f,.321f,climbTime));
            // Clear the corner with the wrist. Raising the fingertips
            // vertically here forced two rapid changes of direction.
            // Turn the long fingers inward as the palms bear weight. This
            // leaves elbow clearance on the short edge of a tall box.
            const float spread=alien?std::lerp(.024f,-.052f,smoothstep(.49f,1.f,amount)):.024f;
            const vec3 fingers{side*spread,.029f*liftFingers,-.183f};
            taskPose(skin,bind,arm+1,side,alien,amount,goal,fingers,release>0?Palm::Planted:Palm::Approach);
        } else if(operate>.001f) {
            // A second input can arrive mid-reach. Keep each confirmed
            // action on its own clock and combine the wrist goals before
            // solving one continuous elbow and hand orientation.
            vec3 wrist{},fingers{};
            float total=0;
            const float yaw=own&&!v.observer?v.yaw:p.yaw;
            const float dip=std::clamp(p.pitch,-.684f,.347f);
            auto guide=[&](float weight,vec3 point,float show,float span,float pushOut,float spread) {
                if(weight<=0)return;
                const auto target=bodyPoint(p,point,yaw,shift);
                const float away=(alien?.583f:.466f)+.107f*pushOut;
                const float height=(alien?1.456f:1.444f)-.508f*low+.31f*dip;
                const float x=std::clamp(target.x,-.24f,.24f);
                const vec3 lowReach{.172f*side+.44f*x,.749f-.124f*low,-.604f};
                const vec3 display{side*(span+(alien?.032f:0.f)+.086f*pushOut)+.154f*x,
                                   height-.102f*pushOut,-away-.43f*shift};
                wrist+=weight*mix(lowReach,display,show);
                fingers+=weight*mix(vec3(.03f*side,-.091f,-.14f),
                    vec3(-side*spread,.024f+.082f*dip,-.192f),show);
                total+=weight;
            };
            if(s) {
                const float collect=1-gear.collect;
                guide(take.a,gear.source,glm::smoothstep(.218f,.564f,collect),.133f,
                      1-glm::smoothstep(.25f,.68f,collect),.109f);
                const float leave=1-gear.drop;
                if(p.spare==Spare::Seals)
                    guide(deposit.a,xyz(p.shelter),glm::smoothstep(.073f,.376f,leave),
                          .117f,1-glm::smoothstep(.28f,.63f,leave),.144f);
                else guide(deposit.a,xyz(p.lureOrigin)+vec3(.14f,.31f,.17f),
                      1-glm::smoothstep(.476f,.741f,leave),.179f,glm::smoothstep(.243f,.616f,leave),.109f);
            }
            const float lock=1-gear.place;
            guide(place.a,xyz(p.shelter),glm::smoothstep(.082f,.337f,lock),.221f,
                  glm::smoothstep(.25f,.68f,lock),.041f);
            const auto rest=point(skin[arm+2],pivot(arm+3));
            const float handling=alien?operate*(1-smoothstep(0.f,.38f,gear::carryWeight(v,index))):operate;
            taskPose(skin,bind,arm+1,side,alien,handling,mix(rest,wrist/total,handling),
                     fingers/total,Palm::Gear);
        } else if(!alien && !instrument && guard>.001f) {
            if(leading) {
                const vec3 wrist{side*(.249f+.067f*flinch),1.377f-.501f*low+.029f*flinch,
                                 -.349f-shift+.083f*flinch};
                taskPose(skin,bind,arm+1,side,false,protect.a,wrist,{-.061f*side,.163f,-.041f});
            } else {
                const vec3 wrist{side*(.185f+.088f*flinch),1.159f-.476f*low+.068f*flinch,
                                 -.284f-shift+.054f*flinch};
                taskPose(skin,bind,arm+1,side,false,protect.b,wrist,{-.136f*side,.106f,-.057f});
            }
        } else if(alien && tag>.001f) {
            if(leading) {
                // A cancelled reach retracts in shoulder space. Following a
                // world point during a sharp turn whips the arm behind us.
                auto goal=v.contactTarget-vec3(0,0,shift);
                if(chest && (p.reachAge || v.match.outcome==Outcome::Contact))
                    goal=bodyPoint(p,shoulderPoint(*chest,root,side),own&&!v.observer?v.yaw:p.yaw,shift);
                if(v.match.wild) {
                    // The unfolding spur, not the fingertips, reaches the
                    // contact point. Let the elbow describe a shallow arc.
                    const float arc=std::sin(3.14159f*std::min(tag,1.f));
                    goal.x+=side*(.047f+.149f*arc);
                    goal.y+=.075f*arc-.043f;
                    goal.z+=.097f+.094f*arc;
                }
                goal.z=std::clamp(goal.z,-1.12f,-.228f);
                goal.x=std::clamp(goal.x,-.891f,.891f);
                const float span=distance(pivot(arm+3),vec3(.344f*side,.370f,-.130f));
                // Turn the wrist towards a lower or receding shoulder as the
                // elbow straightens. Keep all three links at their real length.
                const auto ray=goal-point(skin[arm],pivot(arm+1));
                const float d=length(ray);
                const float upper=distance(pivot(arm+1),pivot(arm+2));
                const float lower=distance(pivot(arm+2),pivot(arm+3));
                auto hand=normalize(vec3(-.066f*side,-.062f,-.297f));
                const float desired=length(ray-hand*span);
                const float reachArm=std::clamp(desired,std::abs(upper-lower)+.065f,upper+lower-.006f);
                if(d>.001f && desired!=reachArm) {
                    const auto axis=ray/d;
                    const auto bend=hand-dot(hand,axis)*axis;
                    const auto cosine=std::clamp((d*d+span*span-reachArm*reachArm)/(2*d*span),-1.f,1.f);
                    const auto normal=length(bend)<.0001f?perpendicular(axis):normalize(bend);
                    hand=axis*cosine+normal*std::sqrt(1-cosine*cosine);
                }
                taskPose(skin,bind,arm+1,side,true,tag,goal-hand*span,hand*span);
            } else {
                const vec3 wrist{side*.454f,1.07f-.394f*low,-.271f-shift};
                taskPose(skin,bind,arm+1,side,true,pursuit.c,wrist,{side*.092f,-.138f,-.211f});
            }
        }
        if(collapse>0 && stagger.c>.001f) {
            // The trailing arm falls free while the hand on the loaded
            // side catches the body. The two species have different spans.
            const bool heavy=side==-v.contactSide;
            const float weight=stagger.c;
            const float height=alien?(heavy?.272f:.414f):(heavy?.63f:.899f)-.34f*(low-.604f);
            const float forward=alien?(heavy?.572f:.359f):(heavy?.276f:.194f);
            vec3 wrist{side*(alien?.436f:heavy?.266f:.177f),height,-forward-shift};
            vec3 direction{-.036f*side,heavy?-.122f:-.157f,heavy?-.137f:-.053f};
            if(!alien&&!heavy) {
                direction={-.166f*side,.029f,.006f};
                wrist=glm::mix(wrist,point(skin[2],{.132f*side,1.192f,-.218f}),kneel);
            } else if(!alien) {
                const auto knee=point(skin[thigh],pivot(thigh+1));
                wrist=glm::mix(wrist,knee+vec3(.043f*side,.098f,.056f),kneel);
                direction=glm::mix(direction,vec3(-.05f*side,-.056f,-.179f),kneel);
            }
            taskPose(skin,bind,arm+1,side,alien,weight,wrist,direction);
        }
    }
}
} // namespace

float resultPitch(const Match& match,int seat,float pitch,float age) {
    if(match.phase!=Phase::Result || match.outcome!=Outcome::Contact ||
       match.winner!=seat || age<=.229f)return 0.f;
    const auto& self=match.players[seat];
    const auto& other=match.players[1-seat];
    const auto v=xyz(bodyOrigin(other))-xyz(bodyOrigin(self));
    const auto distance=std::hypot(v.x,v.z);
    if(distance<.15f || distance>contactRange+.02f ||
       v.x*std::sin(self.yaw)-v.z*std::cos(self.yaw)<.69f*distance)return 0.f;
    const float end=std::atan2(v.y+1.028f-(self.crouched?eyeLow:eyeStanding),distance);
    // Follow the shoulder only as far as the lower centre of the frame.
    // No horizontal steering, no rewind and no adjustment if already low.
    return std::clamp(end+.095f-pitch,-.463f,0.f)*glm::smoothstep(.229f,.941f,age);
}

// Sample fern and brush cover separately from the trunks. Pigment is a
// property of the coat, shared by every limb and both reflection passes.
// It changes appearance only. A target, injury or binding sheds the colour.
glm::vec4 gloamCoat(const Island& land,const Shorebear& animal,glm::vec4 previous,float delta) {
    const bool exposed=!animal.health||animal.target!=-1||animal.warn||animal.bound||animal.recoil||animal.rest;
    float canopy=0.f,leaves=0.f;
    if(!exposed) {
        canopy=land.canopy(animal.feet);
        land.nearby(animal.feet,4.f,4.f,[&](const Island::Cell& cell) {
            for(const auto id:cell.plants) {
                const auto& p=land.plants[id];
                if(p.kind!=Growth::Brush&&p.kind!=Growth::Fern)continue;
                const float x=p.base.x-animal.feet.x,z=p.base.z-animal.feet.z;
                const float reach=p.scale*(p.kind==Growth::Brush?2.6f:2.f);
                leaves+=1.f-glm::smoothstep(0.f,reach*reach,x*x+z*z);
            }
        });
    }
    const auto bark=glm::vec3(.244f,.223f,.194f),moss=glm::vec3(.205f,.271f,.146f);
    const auto hue=glm::mix(bark,moss,glm::smoothstep(.0f,.97f,leaves));
    const glm::vec4 target(hue,glm::smoothstep(.17f,.86f,canopy));
    if(delta<0)return target;
    const float rate=exposed?11.5f:target.w<previous.w?5.f:1.83f;
    auto result=glm::mix(previous,target,1.f-std::exp(-rate*delta));
    // Keep the colour of the last patch during the short reveal.
    if(exposed)return glm::vec4(glm::vec3(previous),result.w);
    return result;
}

void updateGestures(View& v,const Match& m,float delta,const World& w) {
    const bool fresh=m.round!=v.match.round || m.phase==Phase::Waiting||m.tick<v.match.tick;
    if(fresh) {
        v.hands={};v.contactReach=0;v.observed={};v.recall={};v.gait={};
        v.returning={};
        v.focusLight=v.tracing=0;v.contactLatched=false;v.finishAge=2;
    }
    if(w.land)for(unsigned den=outerDens;den<herdSize;++den) {
        auto& coat=v.coats[den-outerDens];
        coat=gloamCoat(*w.land,m.field.bears[den],coat,fresh||!v.match.tick?-1.f:delta);
    }
    const int remote=1-v.seat;
    const auto& last=v.match.players[remote];
    std::shared_ptr<const PoseFrame> departure;
    if(!fresh && last.active && m.players[remote].recalled && !(v.observed[remote]&4))
        departure=std::make_shared<const PoseFrame>(v);
    const bool result=m.phase==Phase::Result;
    if(result)v.finishAge=v.match.phase==Phase::Result?std::min(2.f,v.finishAge+delta):0.f;
    else v.finishAge=2.f;
    const int alien=m.players[0].role==Role::Alien?0:1;
    int recalled=-1;
    for(std::size_t i=0;i<v.returning.size();++i) {
        if(m.pickupOwner[i]<0)v.returning[i]=0;
        else if(!fresh && v.match.pickupOwner[i]<0)v.returning[i]=View::liftCycle;
        else v.returning[i]=std::max(0.f,v.returning[i]-delta);
    }
    for(int i=0;i<2;++i) {
        const auto& before=v.match.players[i];
        const auto& after=m.players[i];
        auto& hand=v.hands[i];
        auto decay=[&](float& clock){clock=std::max(0.f,clock-delta/.68f);};
        // Advance at display rate between server updates. Correct small
        // offsets gradually so a burst of packets cannot jerk the wrist.
        auto follow=[delta](float current,int ticks) {
            const float remaining=ticks*dt,estimate=std::max(0.f,current-delta);
            return current==0 || !ticks || std::abs(estimate-remaining)>.145f?remaining:
                std::lerp(estimate,remaining,1-std::exp(-5.f*delta));
        };
        hand.protectedFor=follow(hand.protectedFor,after.escape);
        hand.veilFor=follow(hand.veilFor,after.pulse);
        hand.swipeFor=after.swipe?follow(hand.swipeFor,after.swipe):
            std::max(0.f,hand.swipeFor-delta);
        decay(hand.collect);decay(hand.place);decay(hand.drop);
        const unsigned flags=unsigned(after.carrying)+2u*after.deployed+4u*after.recalled+8u*(after.spare!=Spare::Unspent);
        const unsigned events=flags&~v.observed[i];
        v.observed[i]=std::uint8_t(flags);
        if(!fresh && (events&1)) {
            hand.collect=1.f;
            for(std::size_t j=0;j<m.pickupOwner.size();++j)
                if(m.pickupOwner[j]==i&&v.match.pickupOwner[j]!=i)hand.source=xyz(w.pickups[j]);
        }
        if(m.wild&&!fresh&&after.pack.harvests!=before.pack.harvests) {
            hand.collect=1.f;
            hand.source=xyz(after.feet)+glm::vec3(std::sin(after.yaw),.3f,-std::cos(after.yaw));
            const int id=fieldPickup(w,v.match,i);
            if(id>=0)hand.source=xyz(resource(w,v.match,unsigned(id)).feet);
        }
        if(m.wild&&!fresh&&after.pack.crafted!=before.pack.crafted&&after.pack.event==FieldEvent::Ward)
            hand.place=1.f;
        if(!fresh && (events&2))hand.place=1.f;
        if(!fresh && (events&8))hand.drop=1.f;
        auto& trace=v.recall[i];
        trace.age=std::min(1.f,trace.age+delta);
        if(trace.age>=.51f)trace.posture.reset();
        if(after.recalled!=before.recalled || after.role!=before.role) {
            // Replant the feet at the shelter. Preserve a raised guard so
            // the sensor glove never cuts back through the eye on arrival.
            const float guard=after.recalled && after.role==before.role?v.gait[i].guard:0.f;
            v.gait[i]={};
            v.gait[i].guard=guard;
        }
        if((events&4) && !fresh && before.active) {
            trace={0,bodyYaw(before),xyz(bodyOrigin(before)),i==remote?departure:nullptr};
            recalled=i;
        }
    }
    const auto& a=m.players[alien];
    const auto& c=m.players[1-alien];
    float contact=0;
    const bool won=m.outcome==Outcome::Contact;
    const float release=motion::sample(motion::finish,v.finishAge).a;
    const bool animal=m.wild&&a.pack.target>=0&&a.pack.target<int(herdSize);
    const bool impact=m.wild&&a.pack.hit>17;
    if((m.phase==Phase::Hunt||won||animal||impact)&&!a.escape&&(!c.escape||animal)) {
        const auto to=animal?xyz(m.field.bears[a.pack.target].feet):xyz(c.feet);
        const auto d=to-xyz(a.feet);
        const float side=d.x*std::cos(a.yaw)+d.z*std::sin(a.yaw);
        // The server and the local forecast use this same reach clock.
        // A sustained approach outside contact range keeps the elbow bent.
        const float distance=std::hypot(d.x,d.z);
        const float age=float(a.reachAge)/reachTicks;
        const float progress=std::lerp(age,glm::smoothstep(0.f,1.f,age),.264f);
        // Near the boundary the hand must stay short of the jacket. A
        // successful touch (or a recall) alone gets the last extension.
        const float shortfall=distance-clawReach(m,a);
        const float load=.301f*glm::smoothstep(-.022f,.228f,shortfall)
                         +.238f*glm::smoothstep(.193f,reachStart-contactRange,shortfall);
        contact=progress*(1.f-load);
        if(shortfall>0 || recovering(a))contact=std::min(contact,.873f);
        if(contact>.025f || won) {
            // Commit to the leading arm for this reach so a small change of
            // target direction does not swap arms midway through a gesture.
            if(!v.contactLatched) v.contactSide=side<-.04f?-1.f:1.f;
            v.contactLatched=true;
            // Preserve the last shoulder offset through cancellation or recall.
            const auto k=1-alien;
            const float low=v.gait[k].ready?v.gait[k].low:(v.seat==k?v.localLow:v.remoteLow);
            const auto torso=rotate(move(xyz(bodyOrigin(c))-vec3(0,.482f*low,0)),-bodyYaw(c),vec3(0,1,0));
            auto touch=animal?to+vec3(0,.97f,0):shoulderPoint(torso,xyz(bodyOrigin(a)),v.contactSide);
            if(animal&&distance>.05f)touch-=vec3(d.x,0,d.z)*(std::min(.52f,distance*.44f)/distance);
            v.contactTarget=bodyPoint(a,touch,a.yaw,0);
        }
        if(impact)contact=.98f;
        if(won)contact=release;
    }
    if(won) v.contactReach=contact;
    else if(recalled==1-alien) v.contactReach=1.f;
    else {
        // An interrupted reach folds at the elbow before the hand drops.
        // Preserve the same release rate on a throttled display.
        const float speed=contact>v.contactReach?65.f:11.5f;
        const float step=(contact-v.contactReach)*(1-std::exp(-delta*speed));
        v.contactReach+=std::max(-4.67f*delta,step);
    }
    if(contact<.01f&&v.contactReach<.067f)v.contactLatched=false;
    const float track=m.outcome==Outcome::Focus?1-glm::smoothstep(.026f,.196f,v.finishAge):recalled==alien?1.f:
                      (won||a.escape||c.escape)?0.f:c.focus;
    v.tracing=std::clamp(v.tracing+delta*(track>0&&!veiled(a)?3.26f:-3.24f),0.f,1.f);
    v.focusLight=veiled(a)?0.f:std::lerp(v.focusLight,track,1-std::exp(-delta*(track>0?36.f:13.f)));
}

void animate(std::array<glm::mat4,jointCount*3>& palettes,const std::array<BindPose,2>& rigs,const View& view,const World& world) {
    const auto& p=view.match.players;
    auto palette=[&](int i){return Pose(palettes.data()+(i==view.seat?jointCount:0),jointCount);};
    const int k=p[0].role==Role::Alien?1:0;
    const auto& c=p[k];
    pose(palette(k),rigs[int(c.role)],view,k==view.seat,world);
    // Solve the receiving body first. Both hunters then share a single
    // contact point, even for an interrupted crouch or a moving target.
    const bool beast=view.match.wild&&p[1-k].pack.target>=0&&p[1-k].pack.target<int(herdSize);
    const bool near=!beast && view.contactReach>0 && !c.escape && !p[1-k].escape &&
        distance(xyz(bodyOrigin(c)),xyz(bodyOrigin(p[1-k])))<reachStart+.41f;
    const auto chest=rotate(move(xyz(bodyOrigin(c))),-bodyYaw(c),vec3(0,1,0))*palette(k)[2];
    pose(palette(1-k),rigs[int(p[1-k].role)],view,k!=view.seat,world,near?&chest:nullptr);
    // The departure remains in the last visible stride, independent of
    // motion at the new position or how many rendered frames were skipped.
    const auto& echo=view.recall[1-view.seat];
    if(echo.posture) {
        const auto role=echo.posture->match.players[1-view.seat].role;
        pose(Pose(palettes.data()+jointCount*2,jointCount),rigs[int(role)],*echo.posture,false,world);
    }
}
} // namespace undertow
