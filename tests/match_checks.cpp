#include "undertow/match.hpp"
#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>

using namespace undertow;
namespace {
constexpr float pi = std::numbers::pi_v<float>;
void check(bool value, const char* what) {
    if (!value) throw std::runtime_error(what);
}
World fixture() {
    World w;
    w.spawns = {Spawn{{-3,0,16},0},Spawn{{5,0,-20},pi}};
    w.pickups = {Vec3{-2,0,11},Vec3{4,0,-15},Vec3{7.5f,0,-2},Vec3{-9.65f,0,3.51f},Vec3{11.65f,0,-7.51f}};
    w.solids = {
        {{-15,-1,-24},{21,0,20}},
        {{-11,3.15f,-6},{15,3.6f,2}},
        {{-11,0,-6},{5,3.15f,2}},
        {{10,0,-6},{15,3.15f,2}},
        {{0,0,2},{3.6f,3.6f,10},Shape::Ramp,-2},
        {{0,0,-14},{3.6f,3.6f,-6},Shape::Ramp,2}
    };
    return w;
}
Match live(const World& w, Phase phase = Phase::Hunt) {
    auto m = newMatch(w);
    for (auto& p : m.players) p.active = true;
    m.phase = phase;
    m.remaining = phase == Phase::Prepare ? prepTicks : huntTicks;
    return m;
}

void traversal() {
    auto w=fixture();
    w.solids.push_back({{-4.f,0,13.65f},{-2.f,1.53f,15.56f}});
    auto m=live(w);
    auto& p=m.players[0];
    Vec3 landing{};
    check(vaultTarget(w,m,0,p,landing)&&std::abs(landing.y-1.53f)<.001f,"find cargo");
    float y=p.feet.y;
    for(int n=0;n<vaultTicks;++n) {
        Input u{std::uint32_t(n+1),1,0,0,0,std::uint16_t(n==0?Jump:0)};
        auto predicted=p;
        predict(w,m,0,predicted,u);
        step(w,m,{u,Input{}});
        check(p.feet.y==predicted.feet.y && p.feet.z==predicted.feet.z && p.vault==predicted.vault,
              "vault divergence");
        check(std::abs(p.feet.y-y)<.116f && (p.feet.z>=15.88f-.0001f || p.feet.y>=1.53f-.0001f),
              "vault clipping or vertical pop");
        check(p.grounded==(n+1==vaultTicks),"vault length");
        y=p.feet.y;
    }
    check(std::abs(p.feet.z-landing.z)<.001f && p.feet.y==landing.y,"vault landing");
    m=live(w);
    w.solids.push_back({{-5,2.54f,13.6f},{-1,3.12f,17.f}});
    check(!vaultTarget(w,m,0,p,landing),"vault through low beam");
    w.solids.pop_back();
    m.players[1].feet=landing;
    check(!vaultTarget(w,m,0,p,landing),"vault through other hunter");
    m=live(w);
    Input jump{1,1,0,0,0,Jump};
    step(w,m,{jump,Input{}});
    check(p.vault>0,"begin vault");
    m.players[1].feet=landing;
    // A protected hunter still blocks the landing.
    m.players[1].escape=escapeWindow;
    for(int n=0;n<vaultTicks;++n)step(w,m,{});
    check(!p.vault && p.feet.z>landing.z+.75f,"landing was occupied in flight");
    m=live(w);
    p.feet={1,0,15};
    const Input side{1,0,1,0,0,Sprint};
    for(int n=0;n<sidestepTicks;++n)step(w,m,{side,Input{}});
    check(sidestepping(p)&&p.feet.x>3.f&&p.feet.x<3.7f,"sidestep distance");
    for(int n=0;n<sidestepCycle;++n)step(w,m,{side,Input{}});
    check(!p.burst&&p.sideHeld,"holding a direction should not repeat sidestep");
    step(w,m,{});
    step(w,m,{side,Input{}});
    check(sidestepping(p),"second sidestep after release");
    auto aim=side;aim.buttons|=Focus;
    step(w,m,{aim,Input{}});
    check(!p.aiming && !p.focus,"sidestep must interrupt focus");
    const Input forward{1,1,0,0,0,Sprint};
    for(int i=0;i<12;++i)step(w,m,{forward,Input{}});
    check(std::hypot(p.velocity.x,p.velocity.z)<6.601f,"lateral boost transferred forward");
    auto base=live(w);
    step(w,base,{aim,side});
    check(!base.players[0].burst && base.players[0].aiming && !base.players[1].burst,"aim or role bypass");
    std::cout<<"Traversal passed / swept vault, blocked landing, sidestep and prediction\n";
}

void movement(const World& w) {
    for (int side : {0,1}) {
        auto m = live(w);
        auto& p = m.players[side];
        p.feet = {1.8f,0,side ? -16.f : 12.f};
        Input cmd{1,1,0,side ? pi : 0.f,0,Sprint};
        float high = 0;
        for (int t = 0; t < 260; ++t) {
            float old = p.feet.y;
            auto predicted = p;
            predict(w,m,side,predicted,cmd);
            std::array<Input,2> in{};
            in[side] = cmd;
            step(w,m,in);
            check(p.feet.y == predicted.feet.y && p.feet.z == predicted.feet.z,
                  "prediction differs from authority");
            check(p.grounded && std::abs(p.feet.y-old) < .065f,"stair discontinuity");
            high = std::max(high,p.feet.y);
            ++cmd.seq;
        }
        check(std::abs(high-3.6f)<.02f && std::abs(p.feet.y)<.02f &&
              (side ? p.feet.z > 10 : p.feet.z < -14),"failed to traverse stairs and bridge");
    }
    auto m = live(w);
    auto& p = m.players[0];
    p.feet = {7.5f,0,10};
    for (int i=0; i<200; ++i) predict(w,m,0,p,{0,1,0,0,0,Sprint});
    check(p.feet.z < -9 && p.feet.y == 0,"underpass");
    for (int i=0; i<200; ++i) predict(w,m,0,p,{0,1,0,0,0,Sprint});
    check(p.feet.z >= -23.69f && p.feet.z < -23.5f,"bounds");
    World low = w;
    low.solids.push_back({{-5,1.32f,12},{-1,2.5f,14}});
    low.solids.push_back({{-5,0,10},{-1,2.5f,10.01f}});
    m = live(low);
    auto move = [&](int ticks, std::uint16_t buttons) {
        for (int i=0;i<ticks;++i) predict(low,m,0,p,{0,1,0,0,0,buttons});
    };
    move(40,Sprint);
    check(p.feet.z > 14.3f && p.feet.z < 14.4f,"wall stop");
    move(32,Crouch);
    move(4,0);
    check(p.crouched && p.feet.z < 14,"headroom under ledge");
    p.velocity.z = -180.f;
    move(80,Sprint);
    check(!p.crouched && p.feet.z > 10.3f && p.feet.z < 10.4f,"stand and stop at thin wall");
    predict(low,m,0,p,{0,0,0,0,0,Jump});
    check(p.feet.y > 0 && !p.grounded,"jump");
    for (int i=0;i<55;++i) predict(low,m,0,p,{});
    check(p.grounded && p.feet.y == 0,"land");
    m.water = .75f;
    move(8,Sprint);
    predict(low,m,0,p,{0,0,1,0,0,Sprint});
    predict(low,m,0,p,{0,0,1,0,0,Sprint});
    check(p.splashing,"sprint splash");
    auto pace=[&](Role role,float water) {
        Hunter h{};
        h.active=h.grounded=true;
        h.feet={7.5f,0,10};
        h.role=role;
        m.water=water;
        for(int i=0;i<22;++i)predict(w,m,0,h,{0,1,0,0,0,Sprint});
        return -h.velocity.z;
    };
    const float dry=pace(Role::Cyborg,-.25f);
    check(std::abs(dry-pace(Role::Alien,-.25f))<.001f,"dry sprint should be even");
    const float flooded=pace(Role::Alien,.75f);
    check(flooded<dry && flooded>pace(Role::Cyborg,.75f)+1.f,"high tide traction");
}

void roundRules(const World& w) {
    Match m = newMatch(w);
    auto& a = m.players[0];
    auto& b = m.players[1];
    a.active = true;
    step(w,m,{});
    check(m.phase == Phase::Waiting,"solo start");
    b.active = true;
    a.feet = {7.5f,0,6};
    b.feet = {7.5f,0,-10};
    std::array<Input,2> run{Input{1,1,0,0,0,Sprint},Input{1,1,0,pi,0,Sprint}};
    for (int i=0;i<prepTicks-1;++i) step(w,m,run);
    check(m.phase == Phase::Prepare && m.remaining == 1 &&
          a.feet.z > w.divideZ && b.feet.z < w.divideZ,"prep divider or duration");
    step(w,m,run);
    check(m.phase == Phase::Hunt && m.remaining == huntTicks,"hunt transition");
    run[1].buttons|=Strike;
    for(int i=0;i<reachTicks;++i)step(w,m,run);
    check(m.phase == Phase::Result && m.winner == 1 && m.score[1] == 1,"alien touch");
    Input ready{12,0,0,0,0,Ready};
    step(w,m,{ready,Input{}});
    check(a.ready && !b.ready && m.phase == Phase::Result,"single Ready");
    step(w,m,{Input{},ready});
    check(m.round == 2 && a.role == Role::Alien && b.role == Role::Cyborg &&
          m.score[1] == 1 && m.remaining == prepTicks && a.ack == 12,"rematch");
    for (int i=0;i<prepTicks+huntTicks;++i) step(w,m,{});
    check(m.phase == Phase::Result && m.winner == -1 && m.score[1] == 1 &&
          std::abs(m.water-.75f)<.001f,"timeout");
    step(w,m,{ready,ready});
    check(m.round == 3 && a.role == Role::Cyborg,"second rematch");
    b.active = false;
    step(w,m,{});
    check(m.phase == Phase::Waiting && !b.active,"peer left");
}

void gear(const World& w) {
    auto m = live(w,Phase::Prepare);
    m.players[0].feet = {7.5f,0,w.divideZ+.5f};
    m.players[1].feet = {7.5f,0,w.divideZ-.5f};
    Input take{1,0,0,0,0,Interact};
    step(w,m,{take,take});
    check(m.pickupOwner[2]==-1,"shared cell reachable through divider");
    m.phase=Phase::Hunt;m.remaining=huntTicks;
    m.players[1].escape=escapeWindow;
    step(w,m,{take,take});
    check(m.pickupOwner[2] != -1 && m.players[0].carrying != m.players[1].carrying,
          "duplicate or missing shared pickup");
    m = live(w,Phase::Prepare);
    auto& p = m.players[0];
    p.feet = w.pickups[0];
    step(w,m,{Input{1,0,0,0,0,Interact},Input{}});
    check(p.carrying && m.pickupOwner[0] == 0,"pickup");
    Vec3 pos;
    p.feet = {7.5f,0,-1};
    check(!canPlace(w,m,0,pos),"shelter across divider");
    p.feet = {-4,0,10};
    check(canPlace(w,m,0,pos),"valid shelter");
    m.players[1].feet = pos;
    check(!canPlace(w,m,0,pos),"shelter through another player");
    m.players[1].feet = w.spawns[1].feet;
    step(w,m,{Input{2,0,0,0,0,Shelter},Input{}});
    check(p.deployed && !p.carrying && p.shelter.z == pos.z &&
          !lineOfSight(w,m,{-4,1.6f,10},{-4,1.5f,6}),"shelter vision");
    for (int i=0;i<60;++i) predict(w,m,0,p,{0,1,0,0,0,Sprint});
    check(p.feet.z > pos.z+.68f && p.feet.z < pos.z+.71f,"shelter collision");
    check(lineOfSight(w,m,{1,3.8f,2.1f},{1,.2f,10}) &&
          !lineOfSight(w,m,{1,1.4f,2.1f},{1,1.4f,10}),"ramp visibility");
    m = live(w);
    p.feet = {7.5f,0,8};
    m.players[1].feet = {7.5f,0,-10};
    auto focus = [&](int count, float yaw) {
        for (int i=0;i<count;++i) step(w,m,{Input{0,0,0,yaw,0,Focus},Input{}});
    };
    focus(focusDuration-3,0);
    check(p.focus>.9f && m.phase == Phase::Hunt,"focus build");
    focus(focusGrace,.17f);
    check(p.focus>.9f,"brief aiming jitter");
    focus(1,.17f);
    check(p.focus==0,"focus reset");
    focus(focusDuration-1,0);
    check(m.phase == Phase::Hunt,"focus too early");
    focus(1,0);
    check(m.winner == 0 && m.score[0] == 1,"cyborg tag");
}

void tideSeals() {
    for(const auto role:{Role::Cyborg,Role::Alien}) {
        auto w=fixture();
        auto m=live(w,Phase::Prepare);
        auto& p=m.players[0];
        p.role=role;m.players[1].role=role==Role::Alien?Role::Cyborg:Role::Alien;
        p.feet=w.pickups[0];p.shelter=p.feet;p.shelter.z-=2.05f;p.deployed=true;
        const Input take{0,0,0,0,0,Interact};
        step(w,m,{take,Input{}});
        check(hasLure(p)&&canFitSeals(w,m,0)&&!p.seals,"pickup spent the spare");
        auto lookAway=take;lookAway.yaw=pi;
        step(w,m,{lookAway,Input{}});
        check(hasLure(p)&&!canFitSeals(w,m,0),"fitted behind the player");
        w.solids.push_back({{-3,0,10},{-1,2,10.3f}});
        step(w,m,{take,Input{}});
        w.solids.pop_back();
        check(hasLure(p),"fitted through a wall");
        step(w,m,{take,Input{}});
        check(!p.carrying && p.deployed && p.spare==Spare::Seals &&
              p.seals==sealTicks&&!canFitSeals(w,m,0),"seal fitting");
        const Input run{0,1,0,pi*.5f,0,Sprint};
        for(int i=0;i<12;++i)step(w,m,{run,Input{}});
        check(p.seals==sealTicks,"dry running spent charge");
        m.phase=Phase::Hunt;m.water=.75f;m.remaining=huntTicks-floodTicks;
        p.velocity={};
        for(int i=0;i<10;++i)step(w,m,{});
        check(p.seals==sealTicks,"waiting spent charge");
        int wet=0;
        for(int t=0;t<600 && p.seals;++t) {
            Input input=run;
            if(t/60%2)input.yaw=-input.yaw;
            if(t>60 && t<93)input.buttons=Crouch;
            step(w,m,{input,Input{}});
            if(quietWading(m,p)) {
                check(!p.splashing&&!p.crouched,"quiet step revealed or charged");
                ++wet;
            }
        }
        check(wet==sealTicks&&!p.seals && p.deployed,"quiet wading did not last eight moving seconds");
        for(int i=0;i<12;++i)step(w,m,{run,Input{}});
        check(p.splashing,"exhausted seals muted steps");
        p.feet=w.pickups[3];p.velocity={};
        step(w,m,{take,Input{}});
        check(!p.carrying && m.pickupOwner[3]<0 && !p.lure,"spent seals allowed another cell");
    }
}

void signals() {
    tideSeals();
    const auto w=fixture();
    auto m=live(w);
    auto& c=m.players[0];auto& a=m.players[1];
    c.deployed=true;c.shelter={7.55f,0,3};c.feet=w.pickups[3];
    const Input take{0,0,0,0,0,Interact};
    const Input put{0,0,0,0,0,Shelter};
    step(w,m,{take,Input{}});
    check(hasLure(c)&&m.pickupOwner[3]==0,"second cell");
    step(w,m,{put,Input{}});
    check(c.lure==lureTicks&&c.deployed&&lureBeat(c)<0,"arming a lure consumed the shelter");
    for(int i=0;i<lureDelay;++i)step(w,m,{});
    check(lureBeat(c)==0,"lure not audible at first step");
    c.feet=w.pickups[0];
    for(int i=0;i<lureTicks;++i)step(w,m,{take,Input{}});
    check(!c.lure && c.spare==Spare::Lure && !c.carrying && m.pickupOwner[0]<0,"lure reused");
    // Replay a delayed placement command arriving six ticks into the
    // escape window. The remaining cell is a lure, never a second anchor.
    m=live(w);c.feet={-5,0,14};c.shelter=c.feet;
    c.carrying=c.recalled=true;c.escape=escapeWindow-6;
    Vec3 candidate;
    check(!canPlace(w,m,0,candidate),"second shelter proposed after recall");
    step(w,m,{put,Input{}});
    check(!c.deployed && hasLure(c) && !c.lure,"late command spent a protected cell");
    while(c.escape)step(w,m,{});
    step(w,m,{put,Input{}});
    check(c.lure==lureTicks && !c.deployed,"saved decoy unavailable after recall");
    m=live(w);m.remaining=beaconTicks+1;
    c.feet=w.beacon;
    step(w,m,{});
    check(beaconActive(m)&&!m.control[0],"early control");
    step(w,m,{});
    check(m.control[0]==1,"uncontested beacon");
    a.feet=w.beacon;a.feet.x+=1.68f;
    step(w,m,{});
    check(m.control[0]==1 && !m.control[1],"contested beacon");
    m.remaining=1;
    step(w,m,{});
    check(m.winner==0 && m.outcome==Outcome::Beacon,"beacon tiebreak");
    // Control survives a contest. Neither a returning player nor an
    // airborne player can score by passing through the receiver.
    m=live(w);m.remaining=beaconTicks;
    c.feet=w.beacon;a.feet=w.beacon;a.feet.x+=1.68f;
    m.control[0]=beaconGoal-1;m.control[1]=beaconGoal-3;
    step(w,m,{});
    check(m.phase==Phase::Hunt&&m.control[0]==beaconGoal-1,"contested win");
    a.feet=w.spawns[1].feet;c.escape=3;
    step(w,m,{});
    check(m.phase==Phase::Hunt&&m.control[0]==beaconGoal-1,"recall stole control");
    c.escape=0;c.grounded=false;c.feet.y+=.21f;step(w,m,{});
    check(m.phase==Phase::Hunt&&m.control[0]==beaconGoal-1,"midair win");
    c.feet=w.beacon;c.grounded=true;step(w,m,{});
    check(m.phase==Phase::Result&&m.winner==0&&m.outcome==Outcome::Beacon&&
          m.control[0]==beaconGoal&&m.control[1]==beaconGoal-3,"hold did not complete");
    m=live(w);m.remaining=1;c.recalled=true;
    step(w,m,{});
    check(m.winner==1 && m.outcome==Outcome::Recall,"tag lead at the bell");
    m=live(w);m.remaining=1;m.control[0]=99;
    c.feet=w.beacon;a.feet=w.beacon;a.feet.z+=.98f;
    a.reachAge=reachTicks-1;
    step(w,m,{});
    check(m.winner==1&&m.outcome==Outcome::Contact,"last-tick tag lost to control");
    std::cout<<"Field signals passed / lure, contest, timer and last tick priority\n";
}

void delayedSight() {
    auto w=fixture();auto m=live(w);
    auto& c=m.players[0];auto& a=m.players[1];
    c.feet={7.5f,0,8.f};a.feet={7.5f,0,3.8f};
    step(w,m,{});
    const Input track{0,0,0,0,0,Focus,m.tick};
    const Input right{0,0,1,0,0,Sprint};
    for(int i=0;i<9;++i)step(w,m,{Input{},right});
    auto now=m;
    step(w,now,{Input{0,0,0,0,0,Focus},right});
    check(!now.players[0].focus,"expected lateral movement outside the cone");
    step(w,m,{track,right});
    check(c.focus>0 && m.sightAge==10,"delayed aim did not use observed pose");
    auto protectedState=m;
    step(w,protectedState,{track,Input{0,0,0,0,0,Focus}});
    check(!protectedState.players[0].focus,"rewind ignored current veil");
    // Only the current line is blocked. The older sight line is straight ahead.
    w.solids.push_back({{7.65f,0,5.f},{8.6f,3,5.17f}});
    protectedState=m;
    step(w,protectedState,{track,right});
    check(!protectedState.players[0].focus,"rewind ignored current cover");
    w.solids.pop_back();
    while(m.tick-track.viewTick<maxViewAge)step(w,m,{Input{},right});
    step(w,m,{track,right});
    check(!c.focus && !m.sightAge,"stale view tick accepted");
    std::cout<<"Delayed aim passed / bounded history, present cover and veil\n";
}

void counterplay() {
    auto w=fixture();
    auto m=live(w);
    auto& c=m.players[0];
    auto& a=m.players[1];
    c.feet={7.5f,0,5};a.feet={7.5f,0,-10};
    const Input track{0,0,0,0,0,Focus};
    for(int i=0;i<focusDuration-1;++i)step(w,m,{track,Input{}});
    step(w,m,{track,track});
    check(c.focus==0 && veiled(a) && m.winner<0,"last tick pulse must interrupt a track");
    a.feet={7.5f,0,5.9f};
    const Input strike{0,0,0,0,0,Strike};
    for(int i=1;i<veilDuration+veilRecovery;++i) {
        step(w,m,{Input{},strike});
        check(veiled(a)==(i<veilDuration) && recovering(a) && m.phase==Phase::Hunt,
              "pulse duration or contact lockout");
    }
    step(w,m,{});
    check(m.winner==1 && !recovering(a),"contact did not resume after recovery");

    // A pulse disables scoring, but the two players still occupy space. A
    // head-on rush must stop short of the rival's first-person camera.
    m=live(w);
    c.feet={7.5f,0,1};a.feet={7.5f,0,-1};
    std::array<Input,2> rush{Input{0,1,0,0,0,Sprint},Input{0,1,0,pi,0,Sprint|Focus}};
    for(int i=0;i<48;++i) {
        auto first=c,second=a;
        predict(w,m,0,first,rush[0]); predict(w,m,1,second,rush[1]);
        step(w,m,rush);
        check(c.feet.z-a.feet.z>=.779f,"players crossed during pulse");
        check(first.feet.z==c.feet.z && second.feet.z==a.feet.z,"contact used seat order");
    }
    check(c.feet.z-a.feet.z<1.05f,"body separation prevented a legal tag");
    const auto x=c.feet.x;
    for(int i=0;i<10;++i)step(w,m,{Input{0,0,1,0,0,0},Input{}});
    check(c.feet.x>x+.3f,"lost sideways motion upon contact");
    m=live(w);
    c.deployed=true;c.shelter={7.5f,0,1};a.feet=c.feet;a.feet.z+=.98f;
    for(int i=0;i<reachTicks;++i)step(w,m,{Input{},strike});
    check(c.recalled && !c.deployed && c.feet.z==1 && c.escape==escapeWindow &&
          m.winner<0 && !m.score[1],"one-use shelter return");
    a.feet=c.feet;a.feet.z+=.98f;
    for(int i=1;i<escapeWindow;++i)step(w,m,{track,strike});
    check(m.phase==Phase::Hunt && !c.focus && c.escape==1,"escape protection");
    check(!a.reachAge,"preparing reach during recall protection");
    for(int i=0;i<reachTicks;++i)step(w,m,{Input{},strike});
    check(m.winner==1 && m.score[1]==1,"no second recall");
    m=live(w);
    c.feet={7.5f,0,5};a.feet={7.5f,0,-10};
    w.solids.push_back({{6,0,0},{9,3,.07f},Shape::OpenRail});
    step(w,m,{track,Input{}});
    check(c.focus>0,"invisible guardrail blocked tracking");
    w.solids.back().shape=Shape::Solid;
    step(w,m,{track,Input{}});
    check(!c.focus && !c.grace,"hard cover allowed tracking grace");
    PracticePilot first,second;
    auto alternate=m;alternate.players[1].feet={6.95f,0,-9};
    for(int i=0;i<30;++i) {
        auto x=first.sample(w,m,0),y=second.sample(w,alternate,0);
        check(x.yaw==y.yaw && x.pitch==y.pitch && x.forward==y.forward &&
              x.strafe==y.strafe && x.buttons==y.buttons,"bot tracked a silent hidden opponent");
        ++m.tick;++alternate.tick;
    }
    m=live(w,Phase::Prepare);
    const Input ready{0,0,0,0,0,Ready};
    step(w,m,{ready,ready});
    check(m.phase==Phase::Prepare && !a.ready && !c.ready,"early start without shelters");
    c.shelter={-5,0,9};a.shelter={-5,0,-12};c.deployed=a.deployed=true;
    step(w,m,{ready,Input{}});
    check(m.phase==Phase::Prepare && c.ready && !a.ready,"one-sided early start");
    PracticePilot bot;
    step(w,m,{Input{},bot.sample(w,m,1)});
    check(m.phase==Phase::Hunt && !a.ready && !c.ready && m.remaining==huntTicks,"agreed early release");
    m=live(w);
    c.grounded=false;c.feet.y=.025f;c.velocity.y=-3;
    predict(w,m,0,c,{0,0,0,0,0,Jump});predict(w,m,0,c,{});
    check(!c.grounded && c.velocity.y>0 && !c.jumpWindow,"jump immediately before landing was lost");
    const auto up=c.velocity.y;
    predict(w,m,0,c,{0,0,0,0,0,Jump});
    check(c.velocity.y<up,"mid-air double jump");
    c.feet.y=.9f;c.groundWindow=3;c.velocity.y=-.15f;
    predict(w,m,0,c,{0,0,0,0,0,Jump});
    check(c.velocity.y>0 && !c.groundWindow,"late jump after a ledge");
}

void reach() {
    auto w=fixture();auto m=live(w);
    auto& c=m.players[0];auto& a=m.players[1];
    a.feet={7.5f,0,6};c.feet={7.5f,0,6.91f};
    const Input strike{0,0,0,0,0,Strike};
    step(w,m,{Input{},strike});
    check(a.swipe==swipeTicks && !a.reachAge,"Missing out-of-reach gesture");
    for(int i=0;i<swipeTicks;++i)step(w,m,{Input{},strike});
    check(!a.swipe,"One press repeated the free swipe");
    check(!a.reachAge && m.winner<0,"contact behind Mantle");
    c.feet.z=5.06f;
    for(int i=0;i<=reachTicks;++i)step(w,m,{strike,Input{}});
    check(!a.reachAge && m.winner<0,"Mantle scored without choosing to strike");
    step(w,m,{Input{},strike});
    check(a.reachAge==1 && !a.swipe,"A valid reach played a free swipe");
    for(int i=2;i<reachTicks;++i)step(w,m,{});
    check(a.reachAge==reachTicks-1 && m.winner<0,"instant reach");
    step(w,m,{Input{},Input{0,0,0,pi,0,0}});
    check(!a.reachAge && m.winner<0,"turning away during reach");
    c.feet.z=4.49f;
    for(int i=0;i<reachTicks;++i)step(w,m,{Input{},strike});
    check(a.reachAge==reachTicks && m.winner<0,"contact outside range");
    step(w,m,{});
    check(!a.reachAge && m.winner<0,"a missed reach persisted after release");
    step(w,m,{Input{},strike});
    w.solids.push_back({{7,0,5.17f},{8,2,5.23f}});
    step(w,m,{Input{},strike});
    check(!a.reachAge && m.winner<0,"reach through cover");
    w.solids.pop_back();
    c.feet.z=5.06f;
    step(w,m,{Input{},strike});
    for(int i=1;i<reachTicks;++i)step(w,m,{});
    check(m.winner==1 && m.outcome==Outcome::Contact,"clean reach did not land");
}
void boundedRetreat(const World& w) {
    // Backed against the sea wall, turn towards a close opponent while
    // strafing at full speed. Test both sides of the blocked retreat.
    for(int sign:{-1,1}) {
        auto m=live(w);PracticePilot pilot;
        pilot.reset(4,{Tactic::Flank,Difficulty::Standard});
        m.players[0].feet={-3,0,19.49f};
        m.players[1].feet={-3+.62f*sign,0,14.45f};
        bool moved=false;
        for(m.tick=2701;m.tick<2901;++m.tick) {
            auto in=pilot.sample(w,m,0);
            moved|=std::abs(in.strafe)>.85f;
            check(std::abs(in.forward)<=1.001f && std::abs(in.strafe)<=1.001f,
                  "turning in a blocked retreat produced a command outside the network range");
        }
        check(moved,"pilot did not try a sidestep at the sea wall");
    }
}
void botRound(const World& w, int bot, Vec3 opponent, Role role) {
    auto m = live(w,Phase::Prepare);
    PracticePilot pilot;
    auto& p = m.players[bot];
    p.role = role;
    m.players[1-bot].role = role == Role::Cyborg ? Role::Alien : Role::Cyborg;
    std::array<Input,2> in{};
    for (int t=0;t<prepTicks+tickRate*28 && m.phase != Phase::Result;++t) {
        if (t==prepTicks) m.players[1-bot].feet = opponent;
        in[bot] = pilot.sample(w,m,bot);
        step(w,m,in);
    }
    if (!p.deployed || m.winner != bot) {
        std::cerr << "bot " << bot << " as " << (role==Role::Alien?"alien":"cyborg")
                  << " vs " << opponent.x << ' ' << opponent.y << ' ' << opponent.z << " final feet " << p.feet.x << ' ' << p.feet.y << ' '
                  << p.feet.z << " carrying " << p.carrying << " built " << p.deployed << " " << pilot.activity() << '\n';
        throw std::runtime_error("practice route or tag");
    }
    in[bot] = pilot.sample(w,m,bot);
    in[1-bot].buttons = Ready;
    step(w,m,in);
    check(m.round == 2 && m.phase == Phase::Prepare,"practice retry");
}
void practiceSignals() {
    auto w=fixture();
    {
        auto m=live(w);
        auto& p=m.players[1];
        p.feet={-6.f,0,-16.f};p.yaw=pi;p.carrying=p.deployed=true;
        p.shelter={-2,0,-19};
        m.remaining-=8*tickRate;
        PracticePilot pilot;
        pilot.reset(13,{Tactic::Ambush,Difficulty::Standard});
        m.tick=prepTicks+8*tickRate;
        check(!(pilot.sample(w,m,1).buttons&Shelter),"spent a lure at an empty spawn");
        // Heard a runner behind us. A delayed reaction to a coarse sound
        // cell can justify a lure even after the runner goes silent.
        auto& runner=m.players[0];
        runner.feet={-11,0,-19};runner.grounded=true;runner.velocity={5.2f,0,0};
        ++m.tick;
        check(!(pilot.sample(w,m,1).buttons&Shelter),"instant lure on first sound");
        runner.velocity={};
        m.tick+=18;
        for(int i=0;i<=192;++i) {
            auto in=pilot.sample(w,m,1);
            step(w,m,{Input{},in});
            if(i==0)check(p.lure==lureTicks,"ambush did not lay its lure");
            if(i==90)check(p.crouched&&!p.splashing,"pilot announced its exit");
        }
        check(std::hypot(p.lureOrigin.x-p.feet.x,p.lureOrigin.z-p.feet.z)>4.f,
              "pilot waited on its own lure");
    }
    {
        // Ordinary navigation used to spend the dodge simply by turning
        // through a right angle. Protect the step until the pulse closes.
        auto m=live(w);
        PracticePilot pilot;
        pilot.reset(4,{Tactic::Rush,Difficulty::Standard});
        auto& k=m.players[0];
        auto& a=m.players[1];
        k.yaw=pi*.5f;k.grounded=true;
        m.tick=prepTicks;
        for(int t=0;t<100;++t) {
            auto in=pilot.sample(w,m,0);
            step(w,m,{in,Input{}});
            check(!k.burst,"navigation spent the dodge");
        }
        k.feet={-3.f,0,15.f};k.yaw=0;k.velocity={};k.sideHeld=k.crouched=false;
        a.feet={-3.f,0,12.71f};a.pulse=veilCycle;
        for(int t=0;t<40;++t) {
            auto in=pilot.sample(w,m,0);
            if((in.buttons&Sprint)&&std::abs(in.strafe)>.82f&&std::abs(in.forward)<.46f) {
                step(w,m,{in,Input{}});
                break;
            }
            ++m.tick;
        }
        check(sidestepping(k),"ignored the approaching pulse");
    }
    // Either of two silent rivals can track from behind. The warning
    // conveys that someone is tracking, never their bearing or progress.
    auto a=live(w);
    a.players[1].feet={-8,0,12};a.players[1].yaw=pi;
    a.players[0].feet={-6,0,3};a.players[0].focus=.4f;
    auto b=a;b.players[0].feet={-10,0,3};b.players[0].focus=.7f;
    auto quiet=a;quiet.players[0].focus=0;
    PracticePilot left,right,silent;
    for(auto* pilot:{&left,&right,&silent})pilot->reset(9,{Tactic::Ambush,Difficulty::Standard});
    bool reacted=false;
    for(unsigned t=1;t<60;++t) {
        a.tick=b.tick=quiet.tick=t;
        const auto x=left.sample(w,a,1),y=right.sample(w,b,1),z=silent.sample(w,quiet,1);
        check(x.yaw==y.yaw && x.pitch==y.pitch && x.forward==y.forward &&
              x.strafe==y.strafe && x.buttons==y.buttons,"warning disclosed a hidden rival");
        check(!(z.buttons&Focus),"pilot pulsed with no cue");
        if(x.buttons&Focus){check(t>30,"instant pulse from behind");reacted=true;break;}
    }
    check(reacted,"pilot ignored a sustained tracking tone");
}
void beaconGuard() {
    auto w=fixture();
    // The same coarse bearing can come from a runner at either side of
    // a two-metre sound cell, or entirely from a lure. Don't turn towards
    // a silent rival and don't start tracking on hearing alone.
    auto hold=live(w);
    hold.tick=prepTicks+huntTicks-beaconTicks;
    hold.remaining=beaconTicks;
    auto& defender=hold.players[0];
    defender.feet={1.8f,3.6f,-3};defender.yaw=0;
    auto& runner=hold.players[1];
    runner.feet={2.41f,3.6f,1.46f};
    runner.grounded=defender.grounded=true;
    runner.velocity={0,0,-5.4f};
    auto offset=hold;offset.players[1].feet={1.57f,3.6f,1.68f};
    auto decoy=hold;
    auto& hidden=decoy.players[1];
    hidden.lureOrigin=runner.feet;hidden.lure=lureTicks-lureDelay;
    hidden.feet={7.4f,0,-2.f};hidden.velocity={};
    check(!lineOfSight(w,decoy,{1.8f,4.61f,-3.f},{7.4f,1.23f,-2.f}),"decoy must be occluded");
    auto quiet=decoy;quiet.players[1].lure=0;
    auto behind=quiet;behind.players[1].feet=runner.feet;
    std::array<PracticePilot,5> pilot;
    for(auto& b:pilot)b.reset(73);
    bool checkedRear=false,tracked=false;
    for(int t=0;t<218;++t) {
        auto sample=[&](unsigned i,Match& m) {
            auto& p=m.players[0];
            auto u=pilot[i].sample(w,m,0);
            check(std::abs(std::remainder(u.yaw-p.yaw,2*pi))<=3.8f*dt,"instant guard turn");
            p.yaw=u.yaw;p.pitch=u.pitch;p.crouched=u.buttons&Crouch;
            ++m.tick;--m.remaining;
            return u;
        };
        auto a=sample(0,hold),b=sample(1,offset),c=sample(2,decoy);
        auto d=sample(3,quiet),e=sample(4,behind);
        if(t<34) {
            check(a.yaw==b.yaw && a.yaw==c.yaw && a.pitch==b.pitch && b.pitch==c.pitch,
                  "a noise gave away the exact position or a decoy");
            check(d.yaw==e.yaw && d.pitch==e.pitch,"silent approach revealed");
        }
        if(t<9)check(a.yaw==d.yaw,"instant hearing");
        if(t==31)check(std::abs(a.yaw)>.71f && std::abs(d.yaw)<.3f,"running ignored");
        check(!(c.buttons&Focus),"tracked a noise without sight");
        if(t<40)check(!(a.buttons&Focus),"skipped visual reaction time");
        if(t<79 && (a.buttons&Focus))tracked=true;
        if(std::cos(d.yaw)<-.89f)checkedRear=true;
    }
    check(checkedRear && tracked,"missed rear stair or failed to reacquire");
}
void stairApproach() {
    auto w=fixture();
    auto m=live(w);
    m.remaining=beaconTicks;
    m.tick=prepTicks+huntTicks-m.remaining;
    auto& runner=m.players[1];
    runner.feet={1.8f,1.98f,-9.6f};
    runner.yaw=pi;
    runner.recalled=true;
    runner.grounded=true;
    PracticePilot pilot;
    pilot.reset(28,{Tactic::Ambush,Difficulty::Standard});
    // Alternate a glimpse over the deck with a silent, hidden rival.
    // Neither observation is enough to abandon the current approach.
    for(int n=0;n<10;++n) {
        m.players[0].feet=n%2?Vec3{1.8f,0,-18.f}:w.beacon;
        auto cmd=pilot.sample(w,m,1);
        check(std::string_view(pilot.activity())=="beacon" && !(cmd.buttons&Focus),
              "brief glimpse reversed the stair approach");
        step(w,m,{Input{},cmd});
    }
    check(runner.feet.z>-9.12f,"runner stalled below the beacon");
    // Once the same rival stays in view the pilot must engage.
    bool noticed=false;
    for(int n=0;n<36;++n) {
        m.players[0].feet=w.beacon;
        auto cmd=pilot.sample(w,m,1);
        noticed|=std::string_view(pilot.activity())=="chase";
        step(w,m,{Input{},cmd});
    }
    check(noticed,"stair approach ignored a clear sighting");
}
void practiceRecall() {
    auto w=fixture();
    auto m=live(w);
    auto& k=m.players[0];
    auto& a=m.players[1];
    m.tick=prepTicks+17*tickRate;
    m.remaining-=17*tickRate;
    k.feet={1.8f,3.6f,.7f};k.yaw=0;
    a.feet={1.8f,3.6f,-4.9f};a.yaw=pi;
    k.recalled=true;
    k.grounded=a.grounded=true;
    std::array<PracticePilot,2> bots;
    for(auto& pilot:bots)pilot.reset(52,{Tactic::Stalk,Difficulty::Standard});
    // A fresh sighting during protection allows movement only. Never
    // infer a new track from the recall, or attack before grace ends.
    for(int n=0;n<40;++n) {
        k.escape=79-n;
        const auto p=bots[0].sample(w,m,0),q=bots[1].sample(w,m,1);
        check(!((p.buttons|q.buttons)&(Strike|Focus)),"pilot attacked during recall");
        const bool back=std::string_view(bots[0].activity())=="give space";
        const bool approach=std::string_view(bots[1].activity())=="follow";
        if(n<9)check(!back && !approach,"pilot skipped reacquisition after recall");
        if(n==39)check(back && approach,"pilots ignored each other during recall");
        ++m.tick;--m.remaining;
    }
}
void clockAndCrossing() {
    const auto w=fixture();
    auto m=live(w);
    m.remaining=beaconTicks+42;
    m.tick=prepTicks+huntTicks-m.remaining;
    auto plan=[&](Difficulty difficulty) {
        PracticePilot pilot;
        pilot.reset(9,{Tactic::Rush,difficulty});
        pilot.sample(w,m,0);
        return std::string_view(pilot.activity());
    };
    // The timer informs the approach. It must not unlock scoring early.
    check(plan(Difficulty::Standard)=="beacon" && plan(Difficulty::Veteran)=="beacon" &&
          plan(Difficulty::Relaxed)!="beacon" && !beaconActive(m),"early approach or beacon timing");
    m.remaining=beaconTicks+128;
    m.tick=prepTicks+huntTicks-m.remaining;
    check(plan(Difficulty::Standard)!="beacon","approach outside the clock window");

    m.remaining=huntTicks-2*tickRate;
    m.tick=prepTicks+2*tickRate;
    auto& p=m.players[0];
    p.feet={-6.f,3.6f,w.divideZ};
    p.grounded=true;
    check(plan(Difficulty::Standard)=="check lane","rush missed the stair crossing");
    p.grounded=false;
    check(plan(Difficulty::Standard)!="check lane","changed crossing in mid-air");
}
void coveredStart(const World& w) {
    // This seed sent both north-side roles into the crate at the east gate.
    // A pilot should settle on its feet before release, without a forced vault.
    for(const bool swap:{false,true}) {
        auto m=live(w,Phase::Prepare);
        if(swap)std::swap(m.players[0].role,m.players[1].role);
        std::array<PracticePilot,2> pilot;
        for(auto& p:pilot)p.reset(483722,{Tactic::Flank,Difficulty::Standard});
        for(int t=0;t<prepTicks+tickRate/2;++t) {
            step(w,m,{pilot[0].sample(w,m,0),pilot[1].sample(w,m,1)});
            if(t==prepTicks-1)for(const auto& p:m.players)
                check(p.deployed && p.crouched && p.grounded && std::hypot(p.velocity.x,p.velocity.z)<.1f,
                      "flanker could not settle behind cover");
            if(t>=prepTicks)for(const auto& p:m.players)
                check(!p.vault,"flanker forced into a vault on release");
        }
    }
}
void practice(const World& map) {
    practiceSignals();
    beaconGuard();
    stairApproach();
    practiceRecall();
    clockAndCrossing();
    coveredStart(map);
    boundedRetreat(fixture());
    botRound(map,1,map.spawns[0].feet,Role::Alien);
    botRound(map,1,map.spawns[0].feet,Role::Cyborg);
    botRound(map,0,map.spawns[1].feet,Role::Alien);
    botRound(map,1,{1.8f,3.6f,-1.f},Role::Alien);
}
}

int main(int argc, char** argv) try {
    if(argc==2&&std::string_view(argv[1])=="--traversal"){traversal();return 0;}
    if(argc==2&&std::string_view(argv[1])=="--sight"){delayedSight();return 0;}
    if(argc==2&&std::string_view(argv[1])=="--signals"){signals();gear(fixture());return 0;}
    if(argc==2&&std::string_view(argv[1])=="--reach") {
        reach();counterplay();roundRules(fixture());signals();
        std::cout<<"Facing, reach timing, pulse and recall passed.\n";
        return 0;
    }
    if(argc>=2&&std::string_view(argv[1])=="--practice") {
        practice(argc>2?readWorld(argv[2]):fixture());
        std::cout<<"Practice routes, retreat and rematch passed.\n";
        return 0;
    }
    traversal();delayedSight();signals();
    const bool flag = argc > 1 && std::string_view(argv[1]) == "--map";
    if (flag && argc < 3) throw std::runtime_error("Missing --map path");
    const auto map = argc > 1 ? readWorld(argv[flag ? 2 : 1]) : fixture();
    movement(map);
    roundRules(map);
    gear(map);
    counterplay();
    reach();
    practice(map);
    std::cout << "Movement, rounds, pulse, recall, sightlines, early start and practice checks passed.\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << "Match check failed: " << e.what() << '\n';
    return 1;
}
