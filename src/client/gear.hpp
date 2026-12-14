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
