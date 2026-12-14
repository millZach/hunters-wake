#include "play.hpp"
#include "undertow/content.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <utility>

// Drive the normal client with two late snapshots and a known input queue.
// No wall clock, game window, sockets or server timing dependencies.
namespace undertow {
static std::optional<Snapshot> packet;
struct Peer::Impl {};
Peer::Peer(std::uint64_t,NetworkOptions) {}
Peer::~Peer()=default;
void Peer::send(const Input&) {}
std::optional<Snapshot> Peer::poll() { return std::exchange(packet,std::nullopt); }
const std::string& Peer::status() const { static const std::string status="connected";return status; }
bool Peer::failed() const { return false; }
}

namespace {
using namespace undertow;
void checkFinish(const World& world,int seat,int rate) {
    Telemetry metrics;
    Play game(world,{},&metrics);
    View v{};
    auto m=newMatch(world);
    m.tick=60608;m.phase=Phase::Hunt;m.huntElapsed=3600;m.water=.75f;
    auto& me=m.players[seat];
    auto& other=m.players[1-seat];
    me.active=other.active=me.grounded=other.grounded=true;
    me.role=Role::Alien;other.role=Role::Cyborg;
    me.feet={1.12f,3.6f,.083f};me.velocity={-.60f,0,4.01f};me.yaw=-3.045f;
    other.feet={.56f,2.19f,5.12f};other.aiming=true;
    packet.emplace(m,seat);
    Input sprint{};
    sprint.forward=.992f;sprint.strafe=-.124f;sprint.buttons=Sprint;
    for(int i=0;i<21;++i)game.update(dt*.5f,sprint,v);
    m.tick+=2;m.phase=Phase::Result;m.outcome=Outcome::Focus;m.winner=1-seat;
    me.ack=2;me.feet={1.113f,3.6f,.161f};me.velocity={};
    other.aiming=false;
    const auto target=xyz(me.feet)+glm::vec3(0,eyeStanding,0);
    float gap=glm::distance(target,v.eye);
    if(gap<.8f)throw std::runtime_error("Missing sprint forecast");
    for(int i=0;i<rate;++i) {
        if(i%4==0) {
            packet.emplace(m,seat);
            m.tick+=2;me.ack+=2;
        }
        const auto last=v.eye;
        game.update(1.f/rate,sprint,v);
        const float distance=glm::distance(v.eye,target);
        if(!std::isfinite(distance)||distance>gap+.00001f||glm::distance(v.eye,last)>3.2f/rate)
            throw std::runtime_error("Result camera jumped or reversed");
        if(game.confirmed().phase!=Phase::Result||game.localMotion().feet.z!=me.feet.z)
            throw std::runtime_error("Camera changed the stopped motor");
        gap=distance;
    }
    if(gap>.0001f||metrics.peakCorrection<.9f||metrics.finishFirst.size()!=1||
       metrics.finishFirst.front()>.00001f||metrics.finishStep.empty())
        throw std::runtime_error("Missed the result, hid a correction or failed to settle");
    auto next=newMatch(world);
    next.round=m.round+1;next.tick=m.tick+2;next.phase=Phase::Prepare;
    packet.emplace(next,seat);
    game.update(dt,{},v);
    if(glm::distance(v.eye,xyz(next.players[seat].feet)+glm::vec3(0,eyeStanding,0))>.001f)
        throw std::runtime_error("Carried the previous finish into a new round");
}
}

int main(int argc,char** argv) try {
    const auto w=undertow::readWorld(argc>1?argv[1]:"out/bin/data/station.utw");
    for(int seat:{0,1})for(int hz:{30,60,90,120,144,240})checkFinish(w,seat,hz);
    std::cout<<"Late result and next round verified at six rates for both seats.\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
