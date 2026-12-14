#include "motion.hpp"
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
mat4 alignBone(vec3 from,vec3 to,vec3 root,vec3 tip) {
    const vec3 a=normalize(to-from),b=normalize(tip-root);
    vec3 axis=cross(a,b);
    const float dotAB=std::clamp(dot(a,b),-1.f,1.f);
    const quat q=dotAB<-.99999f?angleAxis(3.14159265f,normalize(cross(a,vec3(1,0,0)))) :
        normalize(quat(1+dotAB,axis.x,axis.y,axis.z));
    return move(root)*mat4_cast(q)*move(-from);
}
void leg(Pose skin,const BindPose& bind,int i,vec3 target,float side,float tilt,float bend) {
    const auto hip=xyz(bind[i]),knee=xyz(bind[i+1]),ankle=xyz(bind[i+2]),foot=xyz(bind[i+3]);
    const vec3 root=point(skin[0],hip);
    const float upper=distance(hip,knee),lower=distance(knee,ankle);
    // Two-link inverse kinematics. Bias the knee towards the direction of
    // travel, with clearance between knees in the crouched stance.
    const vec3 dir=normalize(target-root);
    float reach=std::clamp(length(target-root),std::abs(upper-lower)+.0001f,upper+lower-.0001f);
    vec3 pole{side*(.09f+.54f*bend),0,-1};
    const vec3 across=normalize(pole-dir*dot(pole,dir));
    const float along=(upper*upper-lower*lower+reach*reach)/(2*reach);
    const float push=std::sqrt(std::max(0.f,upper*upper-along*along));
    const vec3 joint=root+dir*along+across*push;
    const vec3 end=root+dir*reach;
    skin[i]=alignBone(hip,knee,root,joint);
    skin[i+1]=alignBone(knee,ankle,joint,end);
    skin[i+2]=move(end-ankle)*spin(ankle,{tilt,-side*.05f*bend,0});
    skin[i+3]=skin[i+2]*spin(foot,{-.48f*tilt,0,0});
}

// The right glove comes up alongside the temple sensor. A two-link reach
// preserves arm lengths through the entire blend, including when crouching.
void scanPose(Pose skin,const BindPose& bind,int i,float side,float lift) {
    const vec3 shoulder=xyz(bind[i]),elbow=xyz(bind[i+1]),wrist=xyz(bind[i+2]);
    const vec3 root=point(skin[i-1],shoulder);
    const vec3 natural=point(skin[i+1],wrist);
    const bool high=side>0;
    const auto target=high?point(skin[4],{.147f,1.478f,-.218f}):
                           point(skin[2],{-.103f,1.175f,-.302f});
    const vec3 goal=mix(natural,target,lift)+vec3(0,0,-.143f*std::sin(lift*3.14159265f));
    const auto along=normalize(goal-root);
    const float a=distance(shoulder,elbow),b=distance(elbow,wrist);
    const float length=std::clamp(distance(goal,root),std::abs(a-b)+.0001f,a+b-.0001f);
    const float planar=(a*a-b*b+length*length)/(2*length);
    const float bend=std::sqrt(std::max(.0f,a*a-planar*planar));
    const auto normal=point(skin[i],elbow)-root;
    const vec3 pole=mix(normal,vec3(side*.36f,-.27f,high?.06f:.22f),lift);
    const auto hinge=root+along*planar+normalize(pole-dot(pole,along)*along)*bend;
    const auto end=root+along*length;
    auto orient=[&](vec3 base,vec3 tip,vec3 to,vec3 tipTo,int bone){
        const auto previous=skin[bone];
        skin[bone]=alignBone(point(previous,base),point(previous,tip),to,tipTo)*previous;
    };
    orient(shoulder,elbow,root,hinge,i);
    orient(elbow,wrist,hinge,end,i+1);
    const vec3 finger{side*.216f,.685f,-.173f};
    const auto final=high?point(skin[4],{.080f,1.633f,-.102f}):
                          point(skin[2],{.062f,1.109f,-.289f});
    orient(wrist,finger,end,end+mix(point(skin[i+2],finger)-natural,final-end,lift),i+2);
}

void pose(Pose skin,const BindPose& bind,const View& v,bool own,const World& world) {
    const auto& p=v.match.players[own?v.seat:1-v.seat];
    const bool alien=p.role==Role::Alien;
    const float time=v.seconds;
    const float stride=own?v.localStride:v.stride;
    const float low=own?v.localLow:v.remoteLow;
    const float aim=own?v.localAim:v.remoteAim;
    const float speed=std::hypot(p.velocity.x,p.velocity.z);
    const float run=std::clamp(speed/6.6f,0.f,1.f);
    const float moving=std::clamp(speed/2.19f,0.f,1.f);
    const float jump=(!p.grounded&&p.active)?1.f:0.f;
    const float surge=veiled(p)?1.f:0.f;
    const float breathe=std::sin(time*(alien?2.01f:2.91f));
    const float action=v.reach[own?v.seat:1-v.seat];
    const float gesture=std::sin(std::abs(action)*3.14159265f);
    const float tag=alien?v.contactReach:0.f;
    const float twist=std::sin(stride)*moving;
    const float sway=std::cos(stride)*moving;
    const float drop=(alien?.392f:.456f)*low+.021f+.021f*run+.023f*std::abs(sway)
        +.018f*aim+(own?.046f*v.landing:0.f);
    const float lean=.062f+.21f*run+.197f*surge+.62f*low+.087f*aim+.33f*gesture+.133f*tag;
    const float lift=.0038f*breathe;
    auto pivot=[&](int n){return xyz(bind[n]);};
    skin[0]=move({.023f*sway,-drop+lift,.084f*low})*spin(pivot(0),{-.08f*low,.115f*twist,.032f*sway});
    skin[1]=skin[0]*spin(pivot(1),{-.44f*lean,-.129f*twist,0});
    skin[2]=skin[1]*spin(pivot(2),{-.56f*lean+.012f*breathe,-.103f*twist,-.042f*sway});
    skin[3]=skin[2]*spin(pivot(3),{.54f*lean+.37f*p.pitch,0,0});
    skin[4]=skin[3]*spin(pivot(4),{.43f*lean+.57f*p.pitch,-.027f*std::sin(.93f*time),.011f*breathe});
    // Inverse heading transforms world velocity into body-local travel.
    const vec3 along=vec3(std::cos(p.yaw)*p.velocity.x+std::sin(p.yaw)*p.velocity.z,0,
                           -std::sin(p.yaw)*p.velocity.x+std::cos(p.yaw)*p.velocity.z)/std::max(.05f,speed);
    for(int s=0;s<2;++s) {
        const float side=s?1.f:-1.f;
        const int arm=s?9:5,thigh=s?17:13;
        // Retract a planted foot at precisely the body's translation speed.
        // Use a shorter stance phase at a sprint so the leg can still reach.
        const float cycle=glm::fract(stride/6.2831853f+s*.5f+.19f);
        const float strideLength=strideMetres(speed);
        const float stance=std::min(.57f,.786f/strideLength);
        const float swingT=std::clamp((cycle-stance)/(1-stance),0.f,1.f);
        const float phase=moving*(cycle<stance?1-2*cycle/stance:2*glm::smoothstep(0.f,1.f,swingT)-1);
        const float travel=phase*strideLength*stance*.5f;
        const float airborne=std::sin(3.14159265f*swingT)*moving;
        vec3 ankle=pivot(thigh+2)+along*travel;
        ankle+=vec3(side*.057f*low,airborne*(.108f+.092f*run)+jump*(.122f+.048f*side),.017f*low);
        if(alien)ankle+=vec3(0,-low*.09f,.043f*low);
        if(p.grounded) {
            const float c=std::cos(p.yaw),z=std::sin(p.yaw);
            const auto ground=Vec3{p.feet.x+c*ankle.x-z*ankle.z,p.feet.y,p.feet.z+z*ankle.x+c*ankle.z};
            const float rise=supportOffset(world,v.match,ground);
            ankle.y+=rise+std::max(0.f,.036f*airborne);
        }
        leg(skin,bind,thigh,ankle,side,-airborne*(.21f+.16f*run)+(alien?.44f*low:0),low);
        const float swing=-(.18f+.435f*run)*phase;
        const float reach=surge*(s?.5f:.9f);
        const float extend=std::max(tag*(s?1.f:.31f),gesture*(s?1.f:action<0?.92f:.18f));
        const float raised=(own?.21f:.08f)*run+.12f*low+.08f*jump;
        const float elbow=alien?.18f:.12f;
        skin[arm]=skin[2]*spin(pivot(arm),{.03f,.052f*phase,side*.036f});
        skin[arm+1]=skin[arm]*spin(pivot(arm+1),{
            (swing+raised+lean*.58f+reach*.64f)*(1.f-extend)+(1.52f+.37f*lean)*extend,
            -side*.09f*low+side*.19f*extend,side*(.048f+.15f*run+.2f*low)*(1.f-extend)});
        skin[arm+2]=skin[arm+1]*spin(pivot(arm+2),{
            (elbow+.38f*run+.25f*low+reach*.24f)*(1.f-extend)+.18f*extend,
            side*.12f,-side*.096f});
        skin[arm+3]=skin[arm+2]*spin(pivot(arm+3),{
            -.11f-.17f*run+.032f*breathe+.12f*extend,side*(.13f+.91f*extend),0});
        if(!alien && aim>.0001f)scanPose(skin,bind,arm+1,side,glm::smoothstep(.0f,1.f,aim));
    }
}
} // namespace

void updateGestures(View& v,const Match& m,float delta) {
    if(m.round!=v.match.round || m.phase==Phase::Waiting) {
        v.reach={};v.contactReach=0;
    }
    for(int i=0;i<2;++i) {
        const auto& before=v.match.players[i];
        const auto& after=m.players[i];
        auto& phase=v.reach[i];
        phase=std::copysign(std::max(0.f,std::abs(phase)-delta/.68f),phase);
        if(!before.carrying&&after.carrying)phase=1.f;
        if(!before.deployed&&after.deployed)phase=-1.f;
    }
    const auto& a=m.players[0].role==Role::Alien?m.players[0]:m.players[1];
    const auto& c=m.players[0].role==Role::Alien?m.players[1]:m.players[0];
    float contact=0;
    if((m.phase==Phase::Hunt||m.phase==Phase::Result)&&!recovering(a)&&!a.escape&&!c.escape) {
        const auto d=xyz(c.feet)-xyz(a.feet);
        const float facing=d.x*std::sin(a.yaw)-d.z*std::cos(a.yaw);
        contact=(1-glm::smoothstep(1.03f,2.24f,glm::length(d)))*glm::smoothstep(.03f,.57f,facing);
    }
    v.contactReach=std::lerp(v.contactReach,contact,1-std::exp(-delta*18.f));
}

void animate(std::array<glm::mat4,jointCount*2>& palettes,const std::array<BindPose,2>& rigs,const View& view,const World& world) {
    const auto& p=view.match.players;
    pose(Pose(palettes.data(),jointCount),rigs[int(p[1-view.seat].role)],view,false,world);
    pose(Pose(palettes.data()+jointCount,jointCount),rigs[int(p[view.seat].role)],view,true,world);
}
} // namespace undertow
