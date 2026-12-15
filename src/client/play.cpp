#include "play.hpp"
#include "undertow/field.hpp"
#include "motion.hpp"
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
Play::Play(const World& w,NetworkOptions o,Telemetry* report):world(w),peer(networkId(w),o),stats(report),state(newMatch(w)){
    predicted=state.players[0];yaw=predicted.yaw;lastPosition=xyz(bodyOrigin(predicted));
}
void Play::turn(float dx,float dy) {
    if(state.phase==Phase::Result&&(dx!=0||dy!=0)) {
        // Hand control back from the exact displayed direction, even if
        // the player interrupts the downward movement halfway through.
        pitch+=finishOffset;finishOffset=0;freeLook=true;
    }
    const float zoom=predicted.pack.scoped?(state.roster.rook?.265f:.341f):1.f;
    steer(yaw+.00204f*dx*zoom,pitch-.00204f*dy*zoom);
}
// An agent produces absolute view angles. Mouse zoom must never rescale these.
void Play::steer(float heading,float elevation) {
    yaw=wrapped(heading);
    pitch=std::clamp(elevation,-1.51f,1.51f);
}
// Only the local motor is speculative. Forecast the other body's occupancy
// for the short unacknowledged interval. The projected copy can never move
// a rendered opponent, trigger a recall, award a point or consume a shelter.
void Play::advance(const Input& input) {
    constexpr unsigned horizon=tickRate/5;
    if(lookahead>=horizon) {
        if(stats)++stats->boundedSteps;
        return;
    }
    ++lookahead;
    auto& rival=projected.players[1-seat];
    // Both motors must see the same pair of poses at the start of the
    // step, including on the tick that a hunter runs off a ledge.
    projected.players[seat]=predicted;
    predict(world,projected,seat,predicted,input);
    if(projected.phase!=Phase::Hunt||!rival.active)return;
    if(projected.wild) {
        forecastRival(world,projected,1-seat,rival,.82f);
        // A sprint across a known ring can otherwise run a metre past
        // the catch before confirmation. Consume only the forecast copy.
        for(auto& ring:projected.field.rings[1-seat])
            if(sim::catchInRing(projected.phase,ring,predicted))break;
        return;
    }
    const auto delta=xyz(rival.feet)-xyz(predicted.feet);
    if(glm::dot(delta,delta)>27.f){predicted.reachAge=0;return;}
    // Coast only on observed momentum. A landing, wall or the other
    // capsule can remove a component before the forecast fades out.
    const float fade=1.f-glm::smoothstep(7.f,13.f,float(lookahead));
    forecastRival(world,projected,1-seat,rival,fade);
    if(rival.pulse)--rival.pulse;
    if(rival.escape)--rival.escape;
    if(predicted.role==Role::Alien && advanceReach(world,projected,predicted,rival,(input.buttons&Strike)!=0) &&
       rival.deployed)
        rival.active=false;
}
void Play::confirm(const Snapshot& snap) {
    const auto& m=snap.match;
    const bool reset=!joined || seat!=snap.seat || state.round!=m.round ||
        (state.phase!=Phase::Waiting&&m.phase==Phase::Waiting);
    seat=snap.seat;
    const auto& me=m.players[seat];
    const auto& before=state.players[seat];
    const auto previousOrigin=xyz(bodyOrigin(predicted));
    const auto old=xyz(predicted.feet);
    const bool returned=me.recalled!=before.recalled;
    if(reset || state.phase!=m.phase) {
        const char* phase=m.phase==Phase::Prepare?"prepare":m.phase==Phase::Hunt?"hunt":
                          m.phase==Phase::Result?"result":"waiting";
        std::cout<<"Seat "<<seat<<" / round "<<m.round<<" / "<<phase<<" / "
                 <<(me.role==Role::Alien?"alien":"cyborg")<<" / tick "<<m.tick<<" / water "<<m.water<<std::endl;
    }
    if(!reset && ((me.carrying&&!before.carrying)||(me.deployed&&!before.deployed)||(me.spare!=before.spare))) {
        feedback=1;
        std::cout<<"Confirmed "<<(me.carrying?hasLure(me)?"spare cell":"pickup":
                    me.spare==Spare::Seals?"tide seals":me.spare==Spare::Lure?"lure":"shelter")<<" / tick "<<m.tick<<std::endl;
    }
    if(reset){
        yaw=me.yaw;pitch=me.pitch;
        buttons={};error={};blend=0;stride=0;
        finishOffset=0;freeLook=false;
        remote.clear();pending.clear();feedback=0;
        eyeHeight=me.crouched?eyeLow:eyeStanding;
        clockOffset=time-m.tick*dt;
    }
    if(stats) {
        if(reset)stats->ackPause=0;
        stats->seat=seat;
        if(!stats->snapshots)stats->firstTick=m.tick;
        if(joined) {
            const auto gap=m.tick-state.tick;
            stats->worstGap=std::max(stats->worstGap,gap);
            if(gap>tickRate/snapshotRate)++stats->interpolatedGaps;
            if(state.phase!=Phase::Waiting && m.phase==Phase::Waiting) {
                ++stats->disconnects;
                stats->lastDeparture=m.tick;
            }
        }
        ++stats->snapshots;
        if(!reset && returned)++stats->recalls;
        stats->lastTick=m.tick;
        stats->round=m.round;
        stats->highestRound=std::max(stats->highestRound,m.round);
        if(state.phase!=m.phase && m.phase==Phase::Hunt)++stats->releaseCount;
        if(state.phase!=m.phase && m.phase==Phase::Result)++stats->resultCount;
    }
    const auto previousTick=state.tick;
    const bool rivalRecalled=m.players[1-seat].recalled&&!state.players[1-seat].recalled;
    const auto previousAck=before.ack;
    state=m;joined=true;
    if(snap.clock==MatchClock::Paused)pending.clear();
    while(!pending.empty()&&static_cast<std::int32_t>(pending.front().seq-me.ack)<=0) pending.pop_front();
    predicted=me;
    projected=m;lookahead=0;
    for(const auto& input:pending)advance(input);
    auto position=xyz(predicted.feet);
    const float difference=glm::distance(old,position);
    if(stats && !reset && !returned) {
        stats->correction.push_back(difference);
        if(rivalRecalled)stats->rivalReturn.push_back(difference);
        // The server freezes the round before news of the result reaches
        // either player. Retain that delta both in total and separately.
        if(m.phase==Phase::Result)stats->finishCorrection.push_back(difference);
        if(m.phase==Phase::Prepare||m.phase==Phase::Hunt)stats->liveCorrection.push_back(difference);
        if(difference>stats->peakCorrection) {
            stats->peakCorrection=difference;
            stats->worstTick=m.tick;
        }
        auto& t=*stats;
        const auto depth=static_cast<std::uint32_t>(pending.size());
        t.largestQueue=std::max(t.largestQueue,depth);
        t.ackPause=me.ack==previousAck?t.ackPause+(m.tick-previousTick):0;
        t.longestAckPause=std::max(t.longestAckPause,t.ackPause);
        t.maxAdvance=std::max(t.maxAdvance,me.ack-previousAck);
        const Telemetry::Reconciliation sample{m.tick,previousTick,seq,me.ack,previousAck,depth,
            m.round,m.phase,pose(old),me.feet,predicted.feet,me.velocity,difference};
        auto& peak=m.phase==Phase::Result?t.worstFreeze:t.worstLive;
        if(sample.metres>peak.metres)peak=sample;
        if(difference>.95f) {
            ++t.hardCorrections;
            if(t.discontinuities.size()<16)t.discontinuities.push_back(sample);
        }
    }
    // Stop extrapolating on a result. Its camera starts at the last
    // *displayed* eye, which can trail the motor by a whole tick.
    if(reset||returned||difference>.95f||m.phase==Phase::Result){
        error={};lastPosition=xyz(bodyOrigin(predicted));
    } else {
        const auto delta=previousOrigin-xyz(bodyOrigin(predicted));
        error+=delta;
        lastPosition-=delta;
    }
    const float stamp=m.tick*dt;
    clockOffset=std::lerp(clockOffset,time-stamp,.075f);
    // Recall replaces the old body with an afterimage. A contact needs
    // the shoulder at its final location immediately. On a distant tag
    // the last stretch of the rival's movement can still play out.
    if(!remote.empty()&&(remote.back().pose.recalled!=state.players[1-seat].recalled||
                         state.outcome==Outcome::Contact))remote.clear();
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
        if(b.pose.recalled!=a.pose.recalled)return b.pose;
        auto p=b.pose;
        p.feet=pose(glm::mix(xyz(a.pose.feet),xyz(b.pose.feet),fraction));
        p.yaw=a.pose.yaw+wrapped(b.pose.yaw-a.pose.yaw)*fraction;
        p.pitch=std::lerp(a.pose.pitch,b.pose.pitch,fraction);
        return p;
    }
    return remote.back().pose;
}
void Play::update(float realSeconds,Input input,View& v,bool pulsePressed) {
    // Keep the transport alive while the server clock is stopped. Leave
    // the interpolation fraction and both poses exactly where they were.
    const float delta=v.paused && v.help?0.f:std::clamp(realSeconds,0.f,.125f);
    time+=delta;
    if(auto snap=peer.poll()) {
        v.practice=snap->clock!=MatchClock::Duel;
        v.paused=snap->clock==MatchClock::Paused;
        confirm(*snap);
    }
    if(v.help){buttons={};input={};}
    else buttons.sample(input.buttons,pulsePressed,state.players[seat].role==Role::Alien);
    if(joined&&!peer.failed()) {
        accumulator+=delta;
        while(accumulator>=dt){
            accumulator-=dt;
            input.seq=++seq;input.yaw=yaw;input.pitch=pitch;
            input.buttons=buttons.take();
            if(v.help && v.practice) {
                peer.send(input,true);
                continue;
            }
            if(!input.viewTick && !remote.empty() && needsView(state,state.players[seat],input)) {
                // Date the pose on the previous frame, not a newly polled
                // snapshot which the player has not yet seen.
                const float at=std::clamp(time-delta-clockOffset-2.15f/snapshotRate,
                                          remote.front().seconds,remote.back().seconds);
                input.viewTick=std::uint32_t(std::lround(at*tickRate));
            }
            lastPosition=xyz(bodyOrigin(predicted));
            advance(input);
            peer.send(input);
            pending.push_back(input);if(pending.size()>128)pending.pop_front();
        }
    }
    v.correction=glm::length(error);
    error*=std::exp(-delta*19.f);
    if(v.connected && state.round==v.match.round && predicted.grounded) {
        const auto& prev=v.match.players[seat];
        if(!prev.grounded && prev.velocity.y<-2.f && prev.recalled==predicted.recalled)
            v.landing=std::clamp(-.107f*prev.velocity.y,.0f,1.f);
    }
    v.landing=std::max(0.f,v.landing-5.3f*delta);
    const float height=predicted.crouched?eyeLow:eyeStanding;
    eyeHeight=std::lerp(eyeHeight,height,approach(19.f,delta));
    v.yaw=yaw;v.pitch=pitch;
    // Lead the free swipe immediately on the local wrist. The position
    // of the opponent and every tag still come from the server.
    auto gestures=state;
    gestures.players[seat].swipe=predicted.swipe;
    updateGestures(v,gestures,delta,world);
    if(state.phase==Phase::Result) {
        // The authoritative body is already stationary. Do not rewind
        // the camera at running speed or wait for another input tick.
        const auto goal=xyz(bodyOrigin(predicted))+glm::vec3(0,height,0);
        const bool arriving=v.match.phase!=Phase::Result;
        const bool continuous=v.connected&&v.seat==seat&&v.match.round==state.round;
        if(arriving||!continuous||finishSpan==0) {
            finishFrom=continuous?v.eye:goal;
            const float gap=glm::distance(finishFrom,goal);
            finishSpan=std::min(.54f,.16f+.34f*gap);
            if(gap>1.8f||!lineOfSight(world,state,pose(finishFrom),pose(goal)))finishFrom=goal;
        }
        const auto eye=glm::mix(finishFrom,goal,glm::smoothstep(0.f,finishSpan,v.finishAge));
        if(stats&&continuous) {
            const float step=glm::distance(eye,v.eye);
            if(arriving)stats->finishFirst.push_back(step);
            if(v.finishAge<=finishSpan+delta)stats->finishStep.push_back(step);
        }
        v.eye=eye;
        finishOffset=freeLook?0.f:resultPitch(state,seat,pitch,v.finishAge);
        v.pitch+=finishOffset;
        v.correction=glm::distance(eye,goal);
    } else {
        const auto feet=glm::mix(lastPosition,xyz(bodyOrigin(predicted)),accumulator/dt);
        v.eye=feet+error+glm::vec3(0,eyeHeight-.012f*std::sin(v.landing*3.14159f),0);
    }
    if(stats && joined)stats->offset.push_back(v.correction);
    if(state.wild&&v.match.wild&&v.match.round==state.round&&v.match.tick<=state.tick) {
        const float f=approach(38.f,delta);
        for(unsigned i=0;i<herdSize;++i) {
            auto& from=v.match.field.bears[i];auto& to=state.field.bears[i];
            if(from.health&&to.health&&glm::distance(xyz(from.feet),xyz(to.feet))<1.8f) {
                from.feet=pose(glm::mix(xyz(from.feet),xyz(to.feet),f));
                from.yaw=from.yaw+wrapped(to.yaw-from.yaw)*f;
                from.stride=from.stride+wrapped(to.stride-from.stride)*f;
                if(to.warn)from.warn=to.warn;
            } else from=to;
        }
    } else v.match.field.bears=state.field.bears;
    const auto bears=v.match.field.bears;
    v.match=state;v.seat=seat;
    if(state.wild)for(unsigned i=0;i<herdSize;++i) {
        auto& b=v.match.field.bears[i];
        b.feet=bears[i].feet;b.yaw=bears[i].yaw;b.stride=bears[i].stride;
    }
    v.match.players[seat]=predicted;
    auto other=interpolate();
    v.match.players[1-seat]=other;
    const float speed=std::hypot(other.velocity.x,other.velocity.z);
    stride=std::fmod(stride+strideRate(speed)*delta,2*std::numbers::pi_v<float>);
    v.remoteSpeed=std::min(speed*.25f,1.f);v.stride=stride;
    v.body=joined;
    v.localStride=std::fmod(v.localStride+strideRate(std::hypot(predicted.velocity.x,predicted.velocity.z))*delta,6.2831853f);
    v.localLow=std::clamp((eyeStanding-eyeHeight)/(eyeStanding-eyeLow),0.f,1.f);
    v.remoteLow=std::lerp(v.remoteLow,float(other.crouched),approach(17.f,delta));
    v.localAim=sensorLift(v.localAim,predicted.aiming,delta);
    v.magnification=std::lerp(v.magnification,predicted.pack.scoped?1.f:0.f,approach(21.f,delta));
    v.remoteAim=sensorLift(v.remoteAim,other.aiming,delta);
    blend=std::lerp(blend,(state.phase==Phase::Hunt||state.phase==Phase::Result)?1.f:0.f,approach(3.4f,delta));
    v.hunt=blend; v.seconds=time;
    feedback=std::max(0.f,feedback-delta*3.38f);v.feedback=feedback;
    v.connected=joined&&!peer.failed();v.status=peer.status();v.failed=peer.failed();
    Vec3 plant;
    v.placeable=canPlace(world,v.match,seat,plant);
    v.nearby=nearbyPickup(world,v.match,seat)>=0;
    v.canFit=canFitSeals(world,v.match,seat);
}
} // namespace undertow
