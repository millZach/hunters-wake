#include "play.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <iostream>

namespace undertow {
namespace {
float approach(float speed,float delta) {return 1-std::exp(-speed*delta);}
float wrapped(float a){return std::remainder(a,2*std::numbers::pi_v<float>);}
Vec3 pose(glm::vec3 p){return {p.x,p.y,p.z};}
}
Play::Play(const World& w,NetworkOptions o):world(w),peer(w.fingerprint,o),state(newMatch(w)){
    predicted=state.players[0];yaw=predicted.yaw;lastPosition=xyz(predicted.feet);
}
void Play::turn(float dx,float dy) {
    yaw=wrapped(yaw+.00204f*dx);
    pitch=std::clamp(pitch-.00204f*dy,-1.51f,1.51f);
}
void Play::confirm(const Snapshot& snap) {
    const auto& m=snap.match;
    const bool reset=!joined || seat!=snap.seat || state.round!=m.round ||
        (state.phase!=Phase::Waiting&&m.phase==Phase::Waiting);
    seat=snap.seat;
    const auto& me=m.players[seat];
    const auto& before=state.players[seat];
    const auto old=xyz(predicted.feet);
    if(reset || state.phase!=m.phase) {
        const char* phase=m.phase==Phase::Prepare?"prepare":m.phase==Phase::Hunt?"hunt":
                          m.phase==Phase::Result?"result":"waiting";
        std::cout<<"Seat "<<seat<<" / round "<<m.round<<" / "<<phase<<" / "
                 <<(me.role==Role::Alien?"alien":"cyborg")<<" / tick "<<m.tick<<" / water "<<m.water<<std::endl;
    }
    if(!reset && ((me.carrying&&!before.carrying)||(me.deployed&&!before.deployed))) {
        feedback=1;
        std::cout<<"Confirmed "<<(me.carrying?"pickup":"shelter")<<" / tick "<<m.tick<<std::endl;
    }
    if(reset){
        yaw=me.yaw;pitch=me.pitch;
        queued=0;error={};blend=0;stride=0;
        remote.clear();pending.clear();feedback=0;
        eyeHeight=me.crouched?eyeLow:eyeStanding;
        clockOffset=time-m.tick*dt;
    }
    state=m;joined=true;
    while(!pending.empty()&&static_cast<std::int32_t>(pending.front().seq-me.ack)<=0) pending.pop_front();
    predicted=me;
    for(const auto& input:pending) predict(world,state,seat,predicted,input);
    auto position=xyz(predicted.feet);
    if(reset||glm::distance(old,position)>.95f){
        error={};lastPosition=position;
    } else {
        const auto delta=old-position;
        error+=delta;
        lastPosition-=delta;
    }
    const float stamp=m.tick*dt;
    clockOffset=std::lerp(clockOffset,time-stamp,.075f);
    remote.push_back({state.players[1-seat],stamp});
    while(remote.size()>12) remote.pop_front();
}
Hunter Play::interpolate() const {
    if(remote.empty()) return state.players[1-seat];
    const float t=time-clockOffset-2.15f/snapshotRate;
    if(t<=remote.front().seconds)return remote.front().pose;
    for(std::size_t i=1;i<remote.size();++i){
        const auto& a=remote[i-1];const auto& b=remote[i];
        if(t>b.seconds)continue;
        const float fraction=std::clamp((t-a.seconds)/std::max(.00001f,b.seconds-a.seconds),0.f,1.f);
        auto p=b.pose;
        p.feet=pose(glm::mix(xyz(a.pose.feet),xyz(b.pose.feet),fraction));
        p.yaw=a.pose.yaw+wrapped(b.pose.yaw-a.pose.yaw)*fraction;
        p.pitch=std::lerp(a.pose.pitch,b.pose.pitch,fraction);
        return p;
    }
    return remote.back().pose;
}
void Play::update(float realSeconds,Input input,View& v) {
    float delta=std::clamp(realSeconds,0.f,.125f);time+=delta;
    if(auto snap=peer.poll())confirm(*snap);
    constexpr unsigned edge=Interact|Shelter|Ready|Jump;
    queued|=input.buttons&edge;
    if(joined&&!peer.failed()) {
        accumulator+=delta;
        while(accumulator>=dt){
            accumulator-=dt;
            input.seq=++seq;input.yaw=yaw;input.pitch=pitch;
            input.buttons=std::uint16_t((input.buttons&~edge)|queued);
            queued=0;
            lastPosition=xyz(predicted.feet);
            predict(world,state,seat,predicted,input);
            peer.send(input);
            pending.push_back(input);if(pending.size()>128)pending.pop_front();
        }
    }
    v.correction=glm::length(error);
    error*=std::exp(-delta*19.f);
    const float height=predicted.crouched?eyeLow:eyeStanding;
    eyeHeight=std::lerp(eyeHeight,height,approach(19.f,delta));
    auto feet=glm::mix(lastPosition,xyz(predicted.feet),accumulator/dt);
    v.eye=feet+error+glm::vec3(0,eyeHeight,0);
    v.yaw=yaw;v.pitch=pitch;
    v.match=state;v.seat=seat;
    v.match.players[seat]=predicted;
    auto other=interpolate();
    v.match.players[1-seat]=other;
    const float speed=std::hypot(other.velocity.x,other.velocity.z);
    stride=std::fmod(stride+speed*delta*2.08f,2*std::numbers::pi_v<float>);
    v.remoteSpeed=std::min(speed*.25f,1.f);v.stride=stride;
    blend=std::lerp(blend,(state.phase==Phase::Hunt||state.phase==Phase::Result)?1.f:0.f,approach(3.4f,delta));
    v.hunt=blend; v.seconds=time;
    feedback=std::max(0.f,feedback-delta*3.38f);v.feedback=feedback;
    v.connected=joined&&!peer.failed();v.status=peer.status();v.failed=peer.failed();
    Vec3 plant;
    v.placeable=canPlace(world,v.match,seat,plant);
    v.nearby=nearbyPickup(world,v.match,seat)>=0;
}
} // namespace undertow
