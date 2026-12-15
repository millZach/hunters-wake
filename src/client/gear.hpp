#pragma once
#include "view.hpp"
#include "undertow/content.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace undertow::gear {
using glm::mat4;
using glm::vec3;
constexpr vec3 up{0,1,0},across{1,0,0};
constexpr float tau=6.28318530718f;
inline mat4 at(vec3 v) {return glm::translate(mat4(1),v);}

// Both perspectives use the same point on the animated glove. Briefly
// withdraw the shell during gear work, escape and a two-handed climb.
inline float carryWeight(const PoseFrame& v,int i,bool fingers=false) {
    const auto& p=v.match.players[i];
    const auto& h=v.hands[i];
    const float open=v.match.phase==Phase::Prepare&&!v.match.wild?1-glm::smoothstep(.0f,.43f,v.match.remaining*dt):
                     v.match.phase==Phase::Waiting?0.f:1.f;
    if(p.vault) {
        if(!fingers)return 0.f;
        return open*(1.f-glm::smoothstep(.0f,.20f,1.f-float(p.vault)/vaultTicks));
    }
    const auto work=[&](float t) {
        // At the hip the fingers open after stowing, then close before
        // the arm lifts. A reaching hand has no prop in its palm.
        if(fingers)return glm::smoothstep(.21f,.436f,t)*(1-glm::smoothstep(.60f,.813f,t));
        if(p.role==Role::Alien)return glm::smoothstep(.023f,.224f,t)*(1-glm::smoothstep(.802f,1.f,t));
        return glm::smoothstep(.096f,.364f,t)*(1-glm::smoothstep(.787f,1.f,t));
    };
    const float busy=std::max({work(h.collect),work(h.place),work(h.drop),
                                glm::smoothstep(2.77f,3.58f,h.protectedFor)});
    const float down=(v.match.phase==Phase::Result && v.match.winner==1-i)?
                     glm::smoothstep(.066f,.297f,v.finishAge):0.f;
    const float hide=i==v.seat?0.f:glm::smoothstep(.05f,.47f,p.pack.shade*.01f);
    const float show=open*(1-down)*(1-hide);
    if(fingers)return (1.f-busy)*glm::smoothstep(0.f,.46f,show);
    return (1.f-busy)*show;
}

// Negative values traverse the authored fold and grasp. Begin opening as
// the shells are stowed, with the palms flat before support is needed.
inline float grasp(const PoseFrame& v,int i) {
    return -carryWeight(v,i,true);
}

inline float room(const PoseFrame& v,int i) {
    const auto& p=v.match.players[i];
    const float engaged=p.role==Role::Alien?v.contactReach:v.focusLight;
    return glm::mix(v.gait[i].armRoom,1.f,glm::smoothstep(0.f,.39f,engaged));
}

inline vec3 heading(const PoseFrame& v,int i,float side,float freedom) {
    const auto& p=v.match.players[i];
    const bool alien=p.role==Role::Alien;
    const float lift=i==v.seat?v.localAim:v.remoteAim;
    const float run=v.gait[i].drive.run;
    const float slope=std::clamp(p.pitch,-1.09f,.87f);
    const float tilt=slope*(alien?.75f:.9f)-(alien?.041f:.062f)+.118f*lift-.068f*run;
    const float pitch=std::lerp(-1.204f,tilt,freedom);
    const float swing=std::lerp(.312f,alien?-.182f:-.291f,freedom);
    return glm::normalize(vec3(side*swing,std::sin(pitch),-std::cos(pitch)));
}

// Both gloves and the free ring work in the same frame in first person,
// in the rival's view, in the water and in the near shadow.
struct OrreryPose {
    vec3 across,normal,direction;
    float lift,run;
    vec3 offset(float x,float y,float lead) const {
        return x*across+y*normal+lead*direction;
    }
};
inline OrreryPose orreryPose(const PoseFrame& v,int i) {
    const auto& p=v.match.players[i];
    const float lift=i==v.seat?v.localAim:v.remoteAim;
    const float run=v.gait[i].drive.run*(1-lift);
    const float freedom=room(v,i);
    const float recovery=glm::smoothstep(7.f,21.f,float(p.pack.hit));
    const float dip=.078f+.13f*run-.063f*lift-.075f*recovery;
    const float a=std::lerp(-.85f,std::clamp(p.pitch,-.87f,.92f)-dip,freedom);
    const float sway=(i==v.seat?v.localStride:v.stride);
    const float yaw=-.176f-.163f*run+.026f*lift+.012f*run*std::cos(sway);
    const auto heading=glm::normalize(vec3(yaw,std::sin(a),-std::cos(a)));
    const auto lateral=glm::normalize(glm::cross(heading,up));
    const auto normal=glm::cross(lateral,heading);
    // Brace with both hands. Roll about the shared axis to protect the
    // shoulder, then absorb the contact without steering the camera.
    const auto& gait=v.gait[i];
    const float bank=.107f+.182f*run+.054f*std::sin(2.31f*v.seconds)*(1-lift)+
                     v.contactSide*(.291f*gait.guard-.167f*gait.reaction);
    const auto side=std::cos(bank)*lateral+std::sin(bank)*normal;
    return {side,glm::cross(side,heading),heading,lift,run};
}

inline vec3 orrerySupport(const PoseFrame& v,int i,const OrreryPose& pose,float low,float shift) {
    const float stride=i==v.seat?v.localStride:v.stride;
    const float sway=(1-pose.lift)*v.gait[i].drive.moving;
    const float swing=.019f*std::sin(stride)*sway;
    const float bob=.012f*std::sin(2*stride)*sway+.004f*std::sin(2.91f*v.seconds);
    const float freedom=room(v,i);
    const float lift=pose.lift;
    vec3 wrist(.239f-.041f*lift+swing,
               1.308f-.527f*low-.053f*pose.run+.046f*lift+bob+.226f*pose.direction.y,
               -.238f-.23f*shift-.035f*lift+.079f*(1-freedom));
    const auto& gait=v.gait[i];
    // Tuck the near elbow outside the sightline. Holding this pose
    // high against the eye can hide the other hunter on a low bank.
    wrist+=vec3((.028f-.012f*v.contactSide)*gait.guard,
                -.041f*gait.guard-.035f*gait.reaction,-.034f*gait.guard+.013f*gait.reaction);
    return wrist+pose.offset(-.146f,.026f,.215f);
}

template<class DrawItem>
void fieldPrism(const PoseFrame& v,int i,const BindPose& bind,const mat4* bones,
                 const mat4& model,float weight,DrawItem&& draw) {
    const auto& p=v.match.players[i];
    const auto pose=orreryPose(v,i);
    const auto b=bind[12];
    const auto wrist=vec3(bones[12]*glm::vec4(b.x,b.y,b.z,1));
    auto origin=wrist+pose.offset(-.055f,.103f,.066f)*weight;
    auto axes=mat4(glm::mat3(pose.across,pose.normal,-pose.direction));
    auto base=model*at(origin)*glm::scale(axes,vec3(weight));
    const float release=glm::smoothstep(8.f,22.f,float(p.pack.hit));
    const float light=std::max(v.focusLight,release);
    const float spin=.49f*v.seconds+.87f*pose.lift+1.798f*light;
    draw(Orrery,base,pose.lift,light);
    auto orbit=base*at({0,.024f,-.343f-.034f*light});
    draw(Sundial,glm::rotate(orbit,spin,vec3(0,0,1)),pose.lift,light);
    if(p.pack.empowered())draw(Corolla,base,pose.lift,.4f+.6f*light);
    if(p.pack.hushed()) {
        const auto echo=glm::rotate(base*at({0,.023f,-.238f}),-spin,vec3(0,0,1));
        draw(Sundial,glm::scale(echo,vec3(.782f)),0.f,light);
    }
}

// Mirror the diagonal across the knuckle row in grasp.py. The socket
// centre is expressed relative to each wrist in the open bind pose.
inline vec3 gloveBack(float side) { return glm::normalize(vec3(.838f*side,0,-.546f)); }
inline vec3 gloveSocket(float side) { return -.100f*up-.062f*gloveBack(side); }

template <class DrawItem>
void carried(const PoseFrame& v,int i,const BindPose& bind,const mat4* bones,const mat4& model,DrawItem&& draw) {
    const auto& p=v.match.players[i];
    const bool alien=p.role==Role::Alien;
    const float liftWeight=carryWeight(v,i);
    // An animated arm can be half raised. A rigid grip has to stay full
    // size any time it is in the fist, including mid-pickup and recall.
    if(alien && (liftWeight<.25f || grasp(v,i)>-.9999f))return;
    const float weight=alien?1.f:liftWeight;
    if(weight<.01f)return;
    if(v.match.wild&&!alien) {
        fieldPrism(v,i,bind,bones,model,weight,draw);
        return;
    }
    for(int h=0;h<(alien?2:1);++h) {
        const float side=h?1.f:-1.f;
        const int joint=h?12:8;
        const auto b=bind[joint];
        const vec3 wrist=vec3(bones[joint]*glm::vec4(b.x,b.y,b.z,1));
        const float attack=alien && v.contactSide==side?glm::smoothstep(.0f,.82f,v.contactReach):0.f;
        vec3 origin;
        mat4 frame;
        if(alien) {
            // The grip sits across the knuckles. Use the very same hand
            // matrix as the closed Blender pose in every view and pass.
            const auto palm=glm::mat3(bones[joint]);
            const auto back=gloveBack(side);
            const auto towardThumb=glm::normalize(vec3(-.546f*side,0,-.838f));
            const auto crest=glm::normalize(back+.35f*up);
            frame=mat4(palm*glm::mat3(glm::cross(towardThumb,crest),crest,-towardThumb));
            origin=wrist+palm*gloveSocket(side);
        } else {
            const vec3 axis=glm::normalize(vec3(bones[joint]*glm::vec4(-.217f,.709f,-.095f,1))-wrist);
            const auto forward=glm::normalize(glm::mix(heading(v,i,side,room(v,i)),axis,.079f));
            const auto guide=std::abs(forward.y)>.998f?vec3(0,0,1):up;
            const auto right=glm::normalize(glm::cross(forward,guide));
            const auto normal=glm::cross(right,forward);
            origin=wrist+right*side*.013f+normal*.059f;
            frame=glm::rotate(mat4(glm::mat3(right,normal,-forward)),-side*.169f,vec3(0,0,1));
        }
        const float size=alien?(h?.877f:.841f):1.f;
        auto part=model*at(origin)*glm::scale(frame,vec3(size*weight));
        const float signal=alien?std::max(attack,veiled(p)?.75f:.0f):v.focusLight;
        const float lift=i==v.seat?v.localAim:v.remoteAim;
        const auto item=p.pack.empowered()?(alien?Undertide:Orison):(alien?Spur:Prism);
        draw(item,part,alien?attack:lift,signal);
        if(alien&&v.match.wild) {
            // Anchor the overlapping shell to the forearm. The wrist can
            // turn beneath its leading edge without stretching the shell.
            const auto e=bind[joint-1];
            const auto back=glm::normalize(vec3(e.x-b.x,e.y-b.y,e.z-b.z));
            const auto rail=glm::normalize(glm::cross(back,vec3(0,0,1)));
            const auto line=mat4(glm::mat3(rail,glm::cross(back,rail),back));
            draw(Ravel,model*bones[joint-1]*at({b.x,b.y,b.z})*glm::scale(line,vec3(weight)),
                 attack,signal);
            const float swing=std::clamp(v.hands[i].swipeFor/(swipeTicks*dt),0.f,1.f);
            const float spread=std::max(attack,h?std::sin(swing*3.14159f):0.f);
            const float open=.12f+.42f*spread+(p.pack.empowered()?.095f:0.f);
            if(p.pack.hushed()) {
                auto crest=glm::rotate(part*at({0,.071f,-.253f}),.38f+spread*.23f,across);
                draw(Nacre,glm::scale(crest,vec3(.73f)),spread,signal);
            }
            for(int wing:{-1,1}) {
                auto limb=part*at({wing*.021f,.049f,-.322f});
                limb=glm::rotate(limb,-wing*open,up);
                limb=glm::rotate(limb,-.412f+.674f*spread,across);
                limb=glm::rotate(limb,wing*.273f,vec3(0,0,1));
                if(wing<0)limb=glm::scale(limb,vec3(.86f));
                draw(Nacre,limb,spread,std::max(signal,spread));
            }
        }
    }
}

inline float transfer(const PoseFrame& v,int i) {
    const auto& p=v.match.players[i];
    const auto& hand=v.hands[i];
    const float pickup=glm::smoothstep(.226f,.353f,1-hand.collect);
    if(p.carrying)return pickup;
    // The cuff briefly checks the seal before its light dims with use.
    if(p.seals) {
        const float fill=float(p.seals)/sealTicks;
        const float fit=glm::smoothstep(.16f,.55f,1-hand.drop);
        return pickup*std::lerp(1.f,.17f+.5f*fill,fit);
    }
    const float release=std::max(1-glm::smoothstep(.316f,.446f,1-hand.place),
                                 1-glm::smoothstep(.278f,.416f,1-hand.drop));
    return pickup*release;
}

// The case clears the runners before both shutters close. The rising
// tide can lift the case, but the cradle always stays bolted to the bay.
template <class DrawItem>
void supply(const View& view,std::size_t i,vec3 origin,DrawItem&& draw) {
    const bool spent=view.match.pickupOwner[i]>=0;
    const float age=spent?View::liftCycle-view.returning[i]:0.f;
    const auto lift=glm::rotate(at(origin),float(i)*.9f+.26f,up);
    draw(SupplyWell,lift);
    const float lid=glm::smoothstep(View::liftEnd,View::lidClosed,age);
    if(lid>.0f)for(int side=0;side<2;++side) {
        auto model=glm::rotate(lift,tau*.5f*side,up);
        model=glm::translate(model,vec3(0,.014f,.294f));
        draw(WellDoor,model,.285f*(1-lid));
    }
    if(age>=View::liftEnd)return;
    const float water=view.match.water-.075f+.025f*std::sin(view.seconds*2.9f+float(i));
    const float height=std::lerp(std::max(.004f,water-origin.y),-.639f,glm::smoothstep(View::liftStart,View::liftEnd,age));
    const auto tray=glm::translate(lift,vec3(0,height,0));
    draw(Supply,tray,spent?1.f:0.f,i>=3?1.f:0.f);
    if(age<View::liftStart)draw(PowerCell,glm::translate(tray,vec3(0,.45f,0)),i>=3?0.f:1.f,spent?.11f:.813f);
}

// Preserve the complete opaque footprint at the authoritative placement
// tick. Only the rotary locks and face hardware slide outwards.
template <class DrawItem>
void shelter(const Hunter& p,float progress,DrawItem&& draw) {
    const bool shell=p.role==Role::Alien;
    const auto base=at(xyz(p.shelter));
    const float turn=glm::smoothstep(.014f,.633f,progress);
    const float open=glm::smoothstep(.239f,.793f,progress);
    const float power=.069f+.939f*glm::smoothstep(.478f,.932f,progress);
    draw(Cover,base,float(shell),progress);
    for(float sign:{-1.f,1.f}) {
        auto lock=glm::translate(base,vec3(0,.974f,sign*.329f));
        lock=glm::rotate(lock,sign*tau*.25f,across);
        lock=glm::rotate(lock,(1-turn)*(shell?-1.45f:1.57f),up);
        draw(AnchorLock,lock,float(shell),power);
        draw(PowerCell,glm::translate(lock,vec3(0,.023f,0)),float(shell),power);
        for(int j=0;j<6;++j) {
            auto panel=glm::rotate(lock,(j+.5f)*tau/6,up);
            panel=glm::translate(panel,vec3(0,.012f,-.066f-.092f*open));
            panel=glm::rotate(panel,-tau*.25f,across);
            panel=glm::scale(panel,vec3(.797f));
            draw(shell?ShellVane:SteelVane,panel,float(shell),power);
        }
    }
}

// A curved shell or a machined leaf shares each hinge on the floating pod.
// The petals open during the silent delay. The lens follows actual beats.
template <class DrawItem>
void decoy(const Hunter& p,vec3 position,DrawItem&& draw) {
    const bool shell=p.role==Role::Alien;
    const float age=float(lureTicks-p.lure)*dt;
    const float part=std::fmod(float(lureTicks-lureDelay-p.lure),148.f);
    const float beat=lureBeat(p)<0?0.f:1-glm::smoothstep(0.f,7.f,std::fmod(part,18.f));
    const float power=.117f+.099f*glm::smoothstep(.15f,.52f,age)+.784f*beat;
    const auto root=at(position);
    draw(EchoPod,root,float(shell),power);
    for(int j=0;j<6;++j) {
        const float t=age-.021f*(j%3);
        const float angle=.048f+glm::smoothstep(.069f,.464f,t)*(shell?1.44f:1.23f)
                          +.086f*beat;
        auto wing=glm::rotate(root,j*tau/6,up);
        wing=glm::translate(wing,vec3(0,.078f,.119f));
        wing=glm::rotate(wing,angle,across);
        if(shell)wing=glm::rotate(wing,tau*.5f,up);
        draw(shell?ShellVane:SteelVane,wing,float(shell),power);
    }
}
} // namespace undertow::gear
