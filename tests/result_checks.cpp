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
static Input sent;
static bool requestedPause{};
void Peer::send(const Input& input,bool guide) {sent=input;requestedPause=guide;}
std::optional<Snapshot> Peer::poll() { return std::exchange(packet,std::nullopt); }
const std::string& Peer::status() const { static const std::string status="connected";return status; }
bool Peer::failed() const { return false; }
}

namespace {
using namespace undertow;
void checkGuide(const World& w) {
    auto m=newMatch(w);
    m.phase=Phase::Hunt;m.tick=3101;m.huntElapsed=1661;m.remaining=huntTicks-m.huntElapsed;
    m.water=.75f;
    for(auto& p:m.players)p.active=p.grounded=true;
    for(bool solo:{true,false}) {
        Play game(w,{});View v{};
        auto live=solo?MatchClock::Practice:MatchClock::Duel;
        packet.emplace(m,0,live);
        game.update(0,{},v);
        v.help=true;
        const Input accidental{0,1,0,0,0,Jump|Interact|Focus};
        game.update(dt,accidental,v);
        if(requestedPause!=solo || sent.forward!=0 || sent.buttons)
            throw std::runtime_error("Guide leaked a held button or sent the wrong clock state");
        if(solo)packet.emplace(m,0,MatchClock::Paused);
        game.update(dt,accidental,v);
        auto eye=v.eye;
        auto seconds=v.seconds;
        v.options=true;
        for(int i=0;i<600;++i)game.update(.5f*dt,accidental,v);
        if(v.paused!=solo || (v.seconds==seconds)!=solo || (solo && glm::distance(eye,v.eye)>.00001f))
            throw std::runtime_error("Field guide clock or camera drifted");
        v.help=v.options=false;
        game.update(dt,{},v);
        if(requestedPause || sent.buttons || v.seconds<=seconds)
            throw std::runtime_error("Stale interaction on return from guide");
        packet.emplace(m,0,live);
        game.update(dt,{},v);
        if(v.paused)throw std::runtime_error("Guide did not release practice");
    }
}
// A runner leaves a 1.66 m container just as the other hunter arrives
// underneath. Both clients saw a large correction on this frame. Rebuild
// the same ten queued controls, then deliver the two-tick acknowledgment.
void checkCrossing(const World& w,int seat) {
    auto m=newMatch(w);
    m.tick=31958;m.round=8;m.phase=Phase::Hunt;
    m.huntElapsed=1408;m.remaining=5792;m.water=.75f;
    auto& a=m.players[0];auto& k=m.players[1];
    a.active=k.active=a.grounded=k.grounded=true;
    a.role=Role::Alien;k.role=Role::Cyborg;
    a.feet={11.706868f,0,-15.479263f};a.velocity={-.363107f,0,-3.514214f};
    k.feet={11.214032f,1.658f,-16.133905f};k.velocity={6.398381f,0,-.2265845f};
    a.pulse=201;k.escape=70;k.burst=216;
    struct Control {float f,s,yaw;};
    constexpr Control alien[]{
        {.898867f,-.438222f,.350661f},{.916961f,-.398977f,.227328f},
        {.920885f,-.389833f,.103995f},{.954528f,-.298121f,-.019339f},
        {.977143f,-.212585f,-.142672f}};
    constexpr Control cyborg[]{
        {1,0,1.572254f},{1,0,1.585659f},{1,0,1.606231f},
        {.396460f,.918052f,1.729564f},{.186378f,.982478f,1.852897f},
        {.201058f,.979579f,1.976231f}};
    constexpr int ai[]{0,0,1,1,1,2,3,3,4,4},ki[]{0,1,2,2,2,3,3,4,5,5};
    Telemetry metrics;
    Play game(w,{},&metrics);View v{};
    packet.emplace(m,seat);game.update(0,{},v);
    Match ack{};
    for(unsigned i=0;i<10;++i) {
        const auto x=alien[ai[i]],y=cyborg[ki[i]];
        std::array<Input,2> inputs{{{i+1,x.f,x.s,x.yaw},{i+1,y.f,y.s,y.yaw,0,Sprint}}};
        game.turn((inputs[seat].yaw-v.yaw)/.00204f,0);
        game.update(dt,inputs[seat],v);
        step(w,m,inputs);
        if(i==1)ack=m;
    }
    if(ack.players[1].grounded || ack.players[seat].ack!=2 || ack.players[0].velocity.x<1.f)
        throw std::runtime_error("Crossing must make contact at the drop");
    packet.emplace(ack,seat);game.update(0,{},v);
    const auto residual=glm::distance(xyz(m.players[seat].feet),xyz(game.localMotion().feet));
    std::cout<<"Crossing seat "<<seat<<", correction "<<metrics.peakCorrection
             <<", residual "<<residual<<'\n';
    if(metrics.snapshots!=2||metrics.largestQueue!=8||!std::isfinite(residual)||
       metrics.peakCorrection>.03f||residual>.08f)
        throw std::runtime_error("Late contact drove the predicted hunter off course");
}
// Long gaps must not turn the entire pending queue into extra travel.
// Exercise the open stretch from an earlier prep recording, separately
// from precise packet timing, which the original recording did not store.
void checkPredictionLimit(const World& w) {
    Telemetry metrics;
    Play game(w,{},&metrics);View v{};
    auto m=newMatch(w);
    m.tick=69854;m.phase=Phase::Prepare;m.remaining=prepTicks;
    auto& p=m.players[1];
    p.active=m.players[0].active=p.grounded=true;
    p.feet={-.288721f,0,-14.284737f};
    p.velocity={3.955549f,0,-.824286f};p.yaw=2.846802f;
    const Input strafe{0,.089224f,-.996012f,p.yaw};
    packet.emplace(m,1);
    for(int i=0;i<96;++i)game.update(dt,strafe,v);
    float distance=glm::distance(xyz(p.feet),xyz(game.localMotion().feet));
    if(distance<.7f||distance>.82f||metrics.boundedSteps!=84)
        throw std::runtime_error("Prediction drifted beyond the 12-tick horizon");
    m.tick+=2;p.ack=96;
    packet.emplace(m,1);game.update(0,{},v);
    if(metrics.largestQueue||metrics.hardCorrections||metrics.peakCorrection>.82f)
        throw std::runtime_error("Bounded recovery failed to clear stale controls");
}
void checkContactView(const World& w,int seat,int rate) {
    Play game(w,{});
    auto m=newMatch(w);
    m.tick=5969;m.phase=Phase::Hunt;
    auto& a=m.players[seat];auto& c=m.players[1-seat];
    a.active=c.active=a.grounded=c.grounded=true;
    a.role=Role::Alien;c.role=Role::Cyborg;
    a.feet={1.8f,3.6f,-1.2f};a.yaw=a.pitch=0;
    c.feet={1.8f,3.6f,-2.01f};
    packet.emplace(m,seat);
    View v{};
    game.update(dt,{},v);
    ++m.tick;m.phase=Phase::Result;m.outcome=Outcome::Contact;m.winner=seat;
    packet.emplace(m,seat);
    for(int i=0;i<=rate/2;++i) {
        float last=v.pitch;
        game.update(1.f/rate,{},v);
        if((i==0&&v.pitch!=0)||v.pitch>last || last-v.pitch>1.1f/rate)
            throw std::runtime_error("Contact follow jumped or changed direction");
    }
    if(v.pitch>-.07f || v.pitch<-.37f || game.confirmed().players[seat].pitch!=0)
        throw std::runtime_error("Result was not framed independently of aim");
    auto pitch=v.pitch;
    game.turn(1,0);
    for(int i=0;i<rate;++i) {
        game.update(1.f/rate,{},v);
        if(std::abs(v.pitch-pitch)>.00001f)
            throw std::runtime_error("Camera fought manual input or snapped back");
    }
    game.turn(0,4);
    game.update(dt,{},v);
    if(v.pitch>=pitch)throw std::runtime_error("Pitch input blocked during result");
}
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
    checkGuide(w);
    checkPredictionLimit(w);
    for(int seat:{0,1})checkCrossing(w,seat);
    for(int seat:{0,1})for(int hz:{30,60,90,120,144,240}) {
        checkFinish(w,seat,hz);
        checkContactView(w,seat,hz);
    }
    std::cout<<"Late result, contact follow, manual control and next round verified at six rates for both seats.\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
