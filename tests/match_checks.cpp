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
    w.pickups = {Vec3{-2,0,11},Vec3{4,0,-15},Vec3{7.5f,0,-2}};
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
    step(w,m,{});
    check(m.phase == Phase::Hunt && m.remaining == huntTicks,"hunt transition");
    step(w,m,{});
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
    focus(45,0);
    check(p.focus>.9f && m.phase == Phase::Hunt,"focus build");
    focus(1,.17f);
    check(p.focus==0,"focus reset");
    focus(47,0);
    check(m.phase == Phase::Hunt,"focus too early");
    focus(1,0);
    check(m.winner == 0 && m.score[0] == 1,"cyborg tag");
}

void botRound(const World& w, int bot, Vec3 opponent, Role role) {
    auto m = live(w,Phase::Prepare);
    auto& p = m.players[bot];
    p.role = role;
    m.players[1-bot].role = role == Role::Cyborg ? Role::Alien : Role::Cyborg;
    std::array<Input,2> in{};
    for (int t=0;t<prepTicks+tickRate*28 && m.phase != Phase::Result;++t) {
        if (t==prepTicks) m.players[1-bot].feet = opponent;
        in[bot] = practiceInput(w,m,bot);
        step(w,m,in);
    }
    if (!p.deployed || m.winner != bot) {
        std::cerr << "bot " << bot << " final feet " << p.feet.x << ' ' << p.feet.y << ' '
                  << p.feet.z << " carrying " << p.carrying << " built " << p.deployed << '\n';
        throw std::runtime_error("practice route or tag");
    }
    in[bot] = practiceInput(w,m,bot);
    in[1-bot].buttons = Ready;
    step(w,m,in);
    check(m.round == 2 && m.phase == Phase::Prepare,"practice retry");
}
}

int main(int argc, char** argv) try {
    const bool flag = argc > 1 && std::string_view(argv[1]) == "--map";
    if (flag && argc < 3) throw std::runtime_error("Missing --map path");
    const auto map = argc > 1 ? readWorld(argv[flag ? 2 : 1]) : fixture();
    movement(map);
    roundRules(map);
    gear(map);
    botRound(map,1,map.spawns[0].feet,Role::Alien);
    botRound(map,1,map.spawns[0].feet,Role::Cyborg);
    botRound(map,0,map.spawns[1].feet,Role::Alien);
    botRound(map,1,{1.8f,3.6f,-1.f},Role::Alien);
    std::cout << "Movement, rounds, shelter, focus and practice checks passed.\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << "Match check failed: " << e.what() << '\n';
    return 1;
}
