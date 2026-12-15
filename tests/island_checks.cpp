#include "undertow/field.hpp"
#include "undertow/cascade.hpp"
#include "undertow/foliage.hpp"
#include "../src/network/wire.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string_view>

using namespace undertow;
namespace {
void check(bool ok,const char* text) {if(!ok)throw std::runtime_error(text);}
Match alive(const World& w) {
    auto m=newMatch(w);
    for(auto& p:m.players)p.active=true;
    m.phase=Phase::Prepare;m.remaining=prepareTime(w);return m;
}
Vec3 ground(const World& w,float x,float z) {return {x,w.land->elevation(x,z),z};}
void overhead(const World& w) {
    const auto m=alive(w);
    // Recovered eye positions from the south approach. Both the tank
    // and the outer edge of the canopy previously allowed a clear view.
    auto blocked=[&](Vec3 a,Vec3 b) {
        return !lineOfSight(w,m,a,b)&&!lineOfSight(w,m,b,a);
    };
    check(blocked({1.74457f,8.47485f,35.2444f},{-8.77168f,1.204f,-2.54026f}),"sight through intake");
    check(blocked({1.20403f,8.2529f,34.70386f},{-3.75f,1.204f,4.39313f}),"sight through canopy");
    check(blocked({-6,6,16.3f},{-6,6,22.7f}),"sight through tank wall");
    for(float z:{19.72f,-23.72f}) {
        check(blocked({0,8,z},{0,2,z}),"sight through roof");
        for(float y:{2.f,9.f})check(lineOfSight(w,m,{0,y,z-3.1f},{0,y,z+3.1f}),"blocked open passage");
    }
}
void prepare(const World& w) {
    auto m=alive(w);std::array<Input,2> in{};
    check(m.wild && m.remaining==18000 && m.field.bears.size()==10,"island reset");
    const auto& s=*w.land;
    check(s.usableArea>290000 && s.dryArea>280000,"connected terrain footprint");
    const auto a=w.spawns[0].feet,b=w.spawns[1].feet;
    check(std::hypot(a.x-b.x,a.z-b.z)>600,"camps must remain distant");
    int glass=0;
    for(auto& x:s.caches)if(x.type==Material::Glass) {
        ++glass;check(std::abs(x.feet.z-w.divideZ)<splitZone,"rare cache left contested area");
    }
    check(glass==20,"rare cache count");
    // Comparable supplies on the first stretch, even where one path
    // climbs sooner. Keep every stop clear of water, trees and other loot.
    for(int pair=0;pair<3;++pair) {
        float span[2]{};
        for(int seat=0;seat<2;++seat) {
            const auto& item=s.caches[cacheCount-20-6+2*pair+seat];
            check(item.amount==1&&item.type==(pair==1?Material::Wood:Material::Fibre),"trail supply");
            const auto p=item.feet,home=w.spawns[seat].feet;
            span[seat]=std::hypot(p.x-home.x,p.z-home.z);
            check(std::abs(span[seat]-(23+pair*22))<5&&std::abs(p.z)<std::abs(home.z),"trail distance");
            check(s.open(p,1.31f)&&p.y>Island::waterAt(p,0)+.2f,"blocked trail pickup");
            for(auto& other:s.caches)if(&other!=&item)
                check(std::hypot(p.x-other.feet.x,p.z-other.feet.z)>=6,"crowded trail pickup");
        }
        check(std::abs(span[0]-span[1])<4,"mismatched approach distances");
    }
    for(int i=0;i<2;++i){in[i].forward=1;in[i].yaw=w.spawns[i].yaw;}
    for(int t=0;t<42;++t) {
        for(auto& input:in)input.buttons=t==18||t==36?Interact:0;
        step(w,m,in);
    }
    for(auto& p:m.players)check(p.pack.goods==std::array<std::uint8_t,3>{2,2,0},"starter supplies");
    for(auto& input:in){input.forward=0;input.buttons=Shelter;}
    step(w,m,in);
    for(auto& p:m.players)check(p.deployed&&p.pack.goods[0]==0&&p.pack.goods[1]==1,"build and pay once");
    step(w,m,in);
    for(auto& p:m.players)check(p.pack.crafted==1,"duplicate shelter");
    in[0].buttons=Ready;in[1].buttons=0;step(w,m,in);
    check(m.phase==Phase::Prepare,"unilateral early release");
    in[1].buttons=Ready;step(w,m,in);
    check(m.phase==Phase::Hunt&&m.remaining==islandHunt,"consent release");
    auto split=alive(w);
    for(unsigned i=0;i<2;++i) {
        auto z=w.divideZ+(i?-1:1)*(splitZone+.41f);
        split.players[i].feet=ground(w,2,z);in[i]={};in[i].forward=1;in[i].yaw=i?3.14159265f:0;
    }
    for(int j=0;j<70;++j)step(w,split,in);
    for(auto& p:split.players)check(std::abs(p.feet.z-w.divideZ)>=splitZone+.318f,"preparation crossing");
    auto contest=alive(w);
    contest.phase=Phase::Hunt;contest.remaining=islandHunt;
    auto site=s.caches[0].feet;
    for(int i=0;i<2;++i) {
        auto& p=contest.players[i];p.feet=ground(w,site.x+(i?-.65f:.65f),site.z+.5f);
        in[i]={};in[i].buttons=Interact;
    }
    step(w,contest,in);
    check(contest.players[0].pack.goods[0]+contest.players[1].pack.goods[0]==2,"cache double spend");
    auto reset=alive(w);reset.remaining=1;
    step(w,reset,{});
    check(reset.phase==Phase::Hunt&&reset.remaining==islandHunt,"timed release");
}
void snareForecast(const World& w) {
    // Ten unacknowledged sprint inputs, just before the bend at Rain Hall.
    auto m=alive(w);m.phase=Phase::Hunt;m.remaining=islandHunt;
    auto& runner=m.players[1];
    runner.feet=ground(w,-25.39235f,7.012731f);
    runner.velocity={-7.029193f,0,1.253014f};
    auto& ring=m.field.rings[0][0];
    ring={ground(w,-26.05311f,7.729862f),true};
    auto pending=ring;
    auto predicted=runner;
    std::array<Input,2> move{};
    move[1].yaw=-1.747202f;move[1].forward=1;move[1].buttons=Sprint;
    for(int tick=0;tick<10;++tick) {
        predict(w,m,1,predicted,move[1]);
        const bool caught=sim::catchInRing(m.phase,pending,predicted);
        check(caught==(tick==0)&&!pending.active,"snare forecast must catch once");
        check(ring.active==(tick==0),"forecast touched confirmed snare");
        step(w,m,move);
        check(predicted.feet.x==runner.feet.x&&predicted.feet.y==runner.feet.y&&
              predicted.feet.z==runner.feet.z&&predicted.pack.snared==runner.pack.snared,
              "forecast ran past confirmed snare");
    }
    check(!predicted.pack.serial&&runner.pack.event==FieldEvent::Snared,"predicted snare feedback");
}
void workshop(const World& w) {
    auto m=alive(w);auto& p=m.players[0];
    p.pack.goods={5,8,2};p.pack.health=44;
    auto craft=[&](Action button) {
        std::array<Input,2> in{};in[0].buttons=button;in[0].yaw=p.yaw;step(w,m,in);
    };
    auto start=p.feet;p.feet=ground(w,start.x+5,start.z-8);
    craft(Evolve);check(!p.pack.empowered()&&p.pack.goods[2]==2&&p.pack.event==FieldEvent::NeedCamp,"upgrade out of camp");
    p.feet=start;craft(Evolve);
    check(p.pack.empowered()&&p.pack.goods[2]==0&&p.pack.goods[1]==6,"tideglass payment");
    auto paid=p.pack.goods;
    craft(Shroud);
    check(p.pack.event==FieldEvent::Bound&&p.pack.empowered()&&p.pack.goods==paid,"rebind spent glass");
    craft(Mend);check(p.pack.health==92&&p.pack.goods[1]==4,"dressing");
    craft(Decoy);check(p.lure&&p.pack.goods[1]==3,"decoy");
    p.yaw=3.14159265f;
    auto bag=p.pack.goods;craft(Ward);
    check(p.pack.goods==bag&&!m.field.walls[0][0].active,"camp obstruction spent resources");
    p.yaw=1.57079633f;craft(Ward);
    check(m.field.walls[0][0].active&&p.pack.goods[0]==3,"barricade");
    check(!lineOfSight(w,m,{start.x,start.y+.89f,start.z},{start.x+4,start.y+.89f,start.z}),"barricade sight");
    p.yaw=-1.57079633f;craft(Bind);
    auto& snare=m.field.rings[0][0];
    check(snare.active&&p.pack.goods[0]==2&&p.pack.goods[1]==2,"craft snare");
    p.feet=snare.at;step(w,m,{});check(snare.active&&!p.pack.snared,"owner snared");
    m.phase=Phase::Hunt;m.remaining=islandHunt;
    p.feet=start;m.players[1].feet=snare.at;step(w,m,{});
    check(!snare.active&&m.players[1].pack.snared,"snare trigger");
    for(int i=0;i<128;++i)step(w,m,{});
    check(!m.players[1].pack.snared,"snare must release");
    auto bytes=net::encode(m,0);Snapshot back{};
    check(bytes.used<1100&&net::decode({{bytes.bytes.data(),bytes.used}},back),"island packet round trip");
    const auto& state=back.match;
    check(state.wild&&state.players[0].pack.goods==p.pack.goods&&state.players[0].pack.empowered()&&
          state.field.walls[0][0].active&&!state.field.rings[0][0].active&&
          state.field.bears[9].feet.z==m.field.bears[9].feet.z,"island packet data");
    check(!net::decode({{bytes.bytes.data(),bytes.used-1}},back),"truncated packet accepted");
}
void bindings(const World& w) {
    auto m=alive(w);
    for(auto& p:m.players)p.pack.goods={0,6,6};
    std::array<Input,2> in{};
    in[0].buttons=Evolve|Shroud;
    step(w,m,in);
    check(!m.players[0].pack.bonded()&&m.players[0].pack.goods[2]==6,"ambiguous craft paid");
    for(auto& key:in)key.buttons=Shroud;
    step(w,m,in);
    for(auto& key:in)key.buttons=Evolve;
    step(w,m,in);
    for(const auto& p:m.players)
        check(p.pack.hushed()&&p.pack.goods[2]==4&&p.pack.goods[1]==4&&p.pack.crafted==1,
              "power stacked on stealth");
    auto bytes=net::encode(m,0); Snapshot read{};
    check(net::decode({{bytes.bytes.data(),bytes.used}},read)&&read.match.players[1].pack.hushed(),"bond wire");
    auto control=m;control.players[0].pack.bond=Bond::None;
    in={};in[0].buttons=Crouch;in[0].forward=1;in[1].buttons=Crouch;
    m.players[1].pack.shade=80;
    for(int i=0;i<24;++i) {step(w,m,in);step(w,control,in);}
    check(m.players[0].velocity.z<control.players[0].velocity.z-.38f,"Stillwake speed");
    check(m.players[1].pack.shade>=56&&control.players[1].pack.shade==0,"Brineveil needs prior cover");
    auto& source=m.players[0];
    source.pack.target=int(herdSize);source.focus=.34f;
    check(!focusWarning(m,source),"Stillwake revealed the start of a low track");
    source.focus=.54f;
    check(focusWarning(m,source)>0,"Stillwake removed the whole warning");
    source.pack.target=1;
    check(!focusWarning(m,source),"tracking wildlife warned the rival");
    in[1].buttons=Strike;
    step(w,m,in);
    check(!m.players[1].pack.shade,"Brineveil survived commitment");
}
void threats(const World& w) {
    auto m=alive(w);auto& p=m.players[0];auto& b=m.field.bears[0];
    auto at=w.land->dens[0];p.feet=ground(w,at.x,at.z+1);
    step(w,m,{});
    check(b.warn&&p.pack.health==100,"no warning");
    while(b.warn)step(w,m,{});
    check(p.pack.health<100,"predator did not hurt");
    auto prior=p.pack.health;
    p.feet=w.spawns[0].feet;
    for(int j=0;j<110;++j)step(w,m,{});
    check(p.pack.health==prior,"long distance predator");
    p.feet=ground(w,b.feet.x,b.feet.z+.95f);p.pack.health=6;p.deployed=true;p.shelter=w.spawns[0].feet;
    for(int t=0;t<89&&!p.recalled;++t)step(w,m,{});
    check(p.recalled&&!p.deployed&&p.escape&&p.pack.health==100,"wildlife recall");
    m.phase=Phase::Hunt;m.remaining=islandHunt;
    p.feet=ground(w,b.feet.x,b.feet.z+.91f);p.escape=0;p.pack.health=1;b.rest=0;
    for(int t=0;t<89&&m.phase!=Phase::Result;++t)step(w,m,{});
    check(m.outcome==Outcome::Wildlife&&m.winner==1,"wildlife result");
}
void practiceDodge(const World& w) {
    auto m=alive(w);
    m.phase=Phase::Hunt;m.remaining=islandHunt;
    auto& p=m.players[0];auto& rival=m.players[1];
    p.yaw=0;rival.feet=ground(w,p.feet.x,p.feet.z-2.26f);
    PracticePilot pilot;
    int held=0;Vec3 start{};
    for(int tick=0;tick<90&&!held;++tick) {
        start=p.feet;
        const auto cmd=pilot.sample(w,m,0);
        step(w,m,{{cmd,{}}});
        if(sidestepping(p))++held;
    }
    while(held&&held<sidestepTicks) {
        auto cmd=pilot.sample(w,m,0);
        check((cmd.buttons&Sprint)&&std::abs(cmd.strafe)>.82f&&!cmd.forward,"released dodge early");
        step(w,m,{{cmd,{}}});++held;
    }
    check(held==sidestepTicks&&std::hypot(p.feet.x-start.x,p.feet.z-start.z)>1.9f,"short practice dodge");
}
void practiceTrail(const World& w) {
    auto m=alive(w);
    m.phase=Phase::Hunt;m.remaining=islandHunt;m.tick=300;
    auto& p=m.players[0];auto& q=m.players[1];
    p.yaw=0;p.pack.goods={1,3,0};
    q.pulse=veilCycle;q.grounded=true;q.velocity.z=-6.f;
    // Near footfalls in the same audible patch must not reveal which
    // side an unseen hunter took. A second motion is between footfalls.
    const float x=2*std::round(p.feet.x*.5f);
    q.feet={x-.28f,p.feet.y,p.feet.z-6.2f};
    PracticePilot left,right;
    const auto a=left.sample(w,m,0);
    q.feet.x=x+.28f;
    const auto b=right.sample(w,m,0);
    check(a.yaw==b.yaw&&a.pitch==b.pitch&&a.buttons==b.buttons&&a.forward<0&&
          !(a.buttons&(Focus|Sprint)),"hidden footfall gave away a pose");
    ++m.tick;
    q.feet.x=x-2.2f;
    const auto c=left.sample(w,m,0);
    q.feet.x=x+2.2f;
    const auto d=right.sample(w,m,0);
    check(c.yaw==d.yaw&&c.pitch==d.pitch&&c.forward==d.forward,"tracked between steps");
    m.tick+=12;
    const auto e=right.sample(w,m,0);
    q.feet.x=x-2.2f;
    check(e.yaw>left.sample(w,m,0).yaw,"missed a later footfall");
}
void practiceRecovery(const World& w) {
    // Give both pilots the same encounter. After they move, a hidden
    // rival must never steer the next step of the chosen route.
    auto m=alive(w);
    m.phase=Phase::Hunt;m.remaining=islandHunt;m.tick=90;
    auto& c=m.players[0];auto& a=m.players[1];
    a.feet=ground(w,c.feet.x,c.feet.z-2.18f);
    c.yaw=0;a.yaw=3.14159265f;
    c.grounded=a.grounded=true;
    c.velocity={0,0,2.2f};
    PracticePilot pursuer,defender;
    for(int i=0;i<27;++i,++m.tick) {
        pursuer.sample(w,m,1);
        defender.sample(w,m,0);
    }
    c.pack.hit=a.pack.hit=20;
    c.pack.cooldown=a.pack.cooldown=27;
    const auto circle=pursuer.sample(w,m,1);
    check(std::abs(circle.strafe)>.75f&&!(circle.buttons&Strike),"failed to change approach");
    const auto cut=defender.sample(w,m,0);
    check(std::abs(cut.strafe)>.4f&&!(cut.buttons&Focus),"repeated straight retreat");
    ++m.tick;
    auto other=defender;
    a.pulse=veilCycle;
    a.feet.x-=1.5f;
    const auto left=defender.sample(w,m,0);
    a.feet.x+=3.f;
    const auto right=other.sample(w,m,0);
    check(left.yaw==right.yaw&&left.pitch==right.pitch&&left.forward==right.forward&&
          left.strafe==right.strafe&&left.buttons==right.buttons,"detour followed a hidden hunter");
    ++m.tick;
    c.pack.snared=48;
    defender.sample(w,m,0);
    check(std::string_view(defender.activity())!="break away","snare did not end detour");
}
void practiceReadiness(const World& w) {
    auto staging=alive(w);
    staging.tick=61*tickRate;staging.remaining-=staging.tick;
    for(auto& hunter:staging.players) {hunter.deployed=true;hunter.pack.harvests=6;}
    PracticePilot solo,automatic,timed;
    solo.reset(2,{.readiness=Readiness::FollowPlayer});
    timed.reset(2,{.readiness=Readiness::FullTime});
    check(!(solo.sample(w,staging,1).buttons&Ready),"solo opponent offered release early");
    check(automatic.sample(w,staging,1).buttons&Ready,"two independent pilots wait for each other");
    staging.players[0].ready=true;
    ++staging.tick;
    auto go=solo.sample(w,staging,1);
    check(go.buttons&Ready,"solo opponent ignored the player's signal");
    check(!(timed.sample(w,staging,1).buttons&Ready),"timed rehearsal ended early");
    step(w,staging,{{{},go}});
    check(staging.phase==Phase::Hunt,"confirmed solo release");
}
void practiceInventory(const World& w) {
    // Two different supplies can be picked up on consecutive decisions,
    // even while an older snapshot still shows the first one.
    auto gathering=alive(w);
    auto& scout=gathering.players[0];
    scout.feet=w.land->caches[0].feet;
    gathering.tick=88;
    PracticePilot collector;
    check(collector.samplePredicted(w,gathering,0,scout).buttons&Interact,"missed starter supply");
    gathering.tick+=8;
    check(!(collector.samplePredicted(w,gathering,0,scout).buttons&Interact),"collected stale supply twice");
    scout.feet=w.land->caches[1].feet;
    gathering.tick+=2;
    check(collector.samplePredicted(w,gathering,0,scout).buttons&Interact,"blocked a different supply");
    gathering.tick+=26;
    check(collector.samplePredicted(w,gathering,0,scout).buttons&Interact,"lost pickup cannot be retried");
    // With a delayed snapshot a second bandage at 96 health can waste
    // the fibre needed for a bond. A single wound should spend one pair.
    auto m=alive(w);
    auto& p=m.players[1];
    p.pack.goods={0,4,0};p.pack.health=48;
    m.tick=200;
    auto delayed=m;
    PracticePilot pilot;
    for(int i=0;i<24;++i) {
        delayed.tick=200+unsigned(i/2*2);
        const auto cmd=pilot.samplePredicted(w,delayed,1,p);
        check(bool(cmd.buttons&Mend)==(i==0),"duplicate bandage on a delayed inventory");
        step(w,m,{{{},cmd}});
    }
    check(p.pack.health==96&&p.pack.goods[1]==2,"fibre held for a bond");
    m.tick+=5;p.pack.health=41;
    check(pilot.sample(w,m,1).buttons&Mend,"bandage still works after a later wound");
}
void highlands(const World& w) {
    const auto& l=*w.land;
    check(l.elevation(-154,44)>130&&l.cliff(-154,44),"broken western crest");
    check(!l.open({-154,150,44},.31f),"sheer face marked walkable");
    check(!l.clearGround({-218,106,44},{-83,106,44}),"sight through a peak");
    check(l.clearGround({-218,176,44},{-83,176,44}),"air above peaks blocked");
    for(int j=0;j<int(cascade::drops.size());++j) {
        const auto& d=cascade::drops[j];
        const float x=d.lip.x-1.22f;
        check(d.lip.y-d.foot.y>5.f&&l.cliff(x,d.lip.z),"cascade shelf or drop missing");
        check(cascade::bed(x,cascade::center(x,j))<d.lip.y,"dry basin before spill");
        if(j)check(d.lip.y==cascade::drops[j-1].foot.y,"cascade lost a landing");
    }
    check(std::abs(Island::runoff(-124).level-cascade::drops.back().foot.y)<.001f,"disconnected pool");
    for(int i=0;i<=680;++i) {
        float x=-128.f+i*.25f;
        auto [z,height,width]=Island::runoff(x);
        for(float side:{-1.f,1.f})
            check(l.soil(x,z+side*(width+1.15f))>height-.036f,"exposed edge of tributary");
    }
    const auto section=Island::runoff(-74);
    const auto bed=ground(w,-74,section.z);
    check(l.open(bed,.72f)&&bed.y>20&&section.level>bed.y+.13f,"no upland ford");
    check(Island::waterAt(bed,.3f)==section.level&&
          Island::waterAt(ground(w,-74,section.z+18),.3f)==.3f,"creek bounds");
    auto m=alive(w);auto& p=m.players[0];
    p.feet=bed;p.velocity={};p.grounded=true;
    std::array<Input,2> inputs{};auto& in=inputs[0];
    in.forward=1;in.buttons=Sprint;in.yaw=1.57079633f;
    for(int t=0;t<7;++t)step(w,m,inputs);
    check(p.splashing,"no splash above tide level");
    in.buttons=Crouch;
    step(w,m,inputs);check(!p.splashing,"crouch still splashing");
    m=alive(w);p.feet=ground(w,-123,72);in.yaw=-1.57079633f;in.buttons=Sprint;
    for(int t=0;t<100;++t)step(w,m,inputs);
    check(p.feet.x> -126.5f&&p.feet.y<42.f,"climbed a sheer waterfall");
}
void rainHall(const World& w) {
    // Both hunters must be able to reach the same deposit from the tide,
    // craft and descend again using ordinary movement and inventory rules.
    for(int seat=0;seat<2;++seat) {
        auto m=alive(w);
        auto& p=m.players[seat];
        p.feet=Island::pool;
        check(!atCamp(w,m,seat),"pool should stay closed in preparation");
        m.phase=Phase::Hunt;m.remaining=islandHunt;
        for(auto& bear:m.field.bears)bear.health=0;
        p.feet=ground(w,-17.8f,6.6f);p.pack.goods={4,2,0};
        std::array<Input,2> input{};
        auto& cmd=input[seat];
        auto visit=[&](float x,float z) {
            for(int t=0;t<192;++t) {
                const float dx=x-p.feet.x,dz=z-p.feet.z;
                if(std::hypot(dx,dz)<.22f)return;
                cmd.yaw=std::atan2(dx,-dz);cmd.forward=1;cmd.buttons=Sprint;
                float last=p.feet.y;
                step(w,m,input);
                check(std::abs(p.feet.y-last)<.12f,"bridge discontinuity");
            }
            throw std::runtime_error("impassable shell bridge");
        };
        visit(-24.6f,6.6f);visit(-33.85f,8.73f);visit(-43.1f,6.6f);
        Vec3 pos{};
        cmd={};cmd.yaw=1.57f;
        check(!fieldBuildSite(w,m,seat,pos),"sealed the only route to the pool");
        visit(-49.6f,6.6f);
        check(atCamp(w,m,seat)&&fieldPickup(w,m,seat)==int(cacheCount)-2,"missing shared pool");
        cmd={};cmd.buttons=Interact;step(w,m,input);
        check(p.pack.goods[2]==2&&fieldPickup(w,m,seat)<0,"shared glass reused");
        cmd.buttons=seat?Shroud:Evolve;step(w,m,input);
        check(p.pack.bonded()&&!p.pack.goods[2]&&!p.pack.goods[1],"Rain Hall payment");
        visit(-43.1f,6.6f);visit(-33.85f,8.73f);visit(-24.6f,6.6f);visit(-17.8f,6.6f);
        check(!atCamp(w,m,seat)&&p.feet.y<0,"bridge return");
    }
}
void duel(const World& w) {
    // Reuse the flat starting clearing. Use the real motor and cooldowns
    // for each tick, including a pulse interrupt and a swap of the seats.
    const auto origin=w.spawns[0].feet;
    auto face=[&](float gap,bool swap=false) {
        auto m=alive(w);m.phase=Phase::Hunt;m.remaining=islandHunt;
        if(swap)std::swap(m.players[0].role,m.players[1].role);
        auto& p=m.players[swap];auto& q=m.players[!swap];
        p.feet=origin;p.yaw=0;
        q.feet=ground(w,origin.x,origin.z-gap);q.yaw=3.14159265f;
        return m;
    };
    auto m=face(1.47f);
    std::array<Input,2> input{};input[0].buttons=Focus|Scope;
    for(int i=0;i<26;++i)step(w,m,input);
    check(m.players[0].focus>.65f&&m.players[1].pack.health==100,"no instant focus at close range");
    input[1].buttons=Focus;step(w,m,input);
    check(!m.players[0].focus&&veiled(m.players[1]),"pulse breaks focus");
    m=face(1.47f,true);input={};input[0].buttons=Strike;input[0].yaw=3.14159265f;
    for(int i=0;i<reachTicks-1;++i)step(w,m,input);
    check(canStrikeRival(w,m,0,true)&&m.players[1].pack.health==100,"reach preview before impact");
    step(w,m,input);
    check(m.players[1].pack.health==54&&m.players[0].pack.hit,"multiple contacts needed");
    for(int i=0;i<20;++i)step(w,m,input);
    check(m.players[1].pack.health==54,"contact cooldown");
    m=face(1.47f);input={};input[0].buttons=Focus|Scope;
    for(int i=0;i<35;++i)step(w,m,input);
    check(m.players[1].pack.health==65&&m.players[0].pack.cooldown,"Mantle armor");
    m=face(1.47f);m.roster.sail=true;m.players[0].pack.bond=Bond::Power;
    for(int i=0;i<31;++i)step(w,m,input);
    check(m.players[1].pack.health==100,"prism finished before its close focus time");
    step(w,m,input);
    check(m.players[1].pack.health==56&&m.players[0].pack.cooldown,"tideglass bond");

    // The contact at the end of a tap uses the displayed cyborg pose.
    // A fresh wall, dodge, stale date or larger escape wins immediately.
    m=face(1.91f);input={};input[1].yaw=3.14159265f;input[1].buttons=Strike;
    for(int i=0;i<reachTicks-1;++i)step(w,m,input);
    input[1].buttons=0;input[1].viewTick=m.tick-6;
    check(needsView(m,m.players[1],input[1]),"tap lost its displayed pose");
    auto delayed=[&](Match test,unsigned date) {
        auto dated=input;dated[1].viewTick=date;
        step(w,test,dated);return test.players[0].pack.health;
    };
    m.players[0].feet.z+=.19f;
    check(delayed(m,0)==100&&delayed(m,input[1].viewTick)==54,"bounded close contact");
    auto blocked=m;blocked.field.walls[0][0]={{origin.x,origin.y,origin.z-.84f},true};
    check(delayed(blocked,input[1].viewTick)==100,"delayed through barricade");
    blocked=m;blocked.players[0].burst=sidestepCycle;
    check(delayed(blocked,input[1].viewTick)==100,"delayed through dodge");
    check(delayed(m,m.tick-maxViewAge)==100,"stale contact");
    m.players[0].feet.z+=.14f;
    check(delayed(m,input[1].viewTick)==100,"delayed contact too far");

    m=face(3.2f);m.players[0].pack.bond=Bond::Stealth;
    input={};input[0].buttons=Focus|Crouch;
    for(int i=0;i<14;++i)step(w,m,input);
    const float held=m.players[0].focus;
    input[0].yaw=1.f;step(w,m,input);
    check(held>0&&m.players[0].focus==held&&m.players[0].grace==focusGrace-1,"brief correction");
    auto interrupted=m;interrupted.field.walls[0][0]={{origin.x,origin.y,origin.z-1.6f},true};
    step(w,interrupted,input);
    check(!interrupted.players[0].focus,"Stillwake tracked through a wall");
    for(int i=0;i<focusGrace;++i)step(w,m,input);
    check(!m.players[0].focus,"correction exceeded its window");
}
// Step across the two old model seams with the same line through a single
// crown. The nearest metre is open and the observer stays clear of the tree.
void stableCrown(const World& w) {
    World grove;
    grove.leafArea=w.leafArea;
    auto land=std::make_shared<Island>();
    land->grid.resize(Island::cx*Island::cz);
    auto& c=land->grid[Island::row(0)*Island::cx+Island::col(0)];
    c.low=-2;c.high=27;c.plants={0};
    land->plants.push_back({{},0,1,Growth::Fir});
    grove.land=land;
    for(auto kind:{Growth::Fir,Growth::Cedar,Growth::Pine}) {
        land->plants[0].kind=kind;
        for(float seam:{23.f,76.f}) {
            float deepest=0,change=0;
            for(float h:{8.f,10.f,14.f})for(float x:{-1.f,0.f,1.f}) {
                auto through=[&](float range) {
                    const float r=range/foliage::band(1.f,foliage::variation(0));
                    const float z=std::sqrt(r*r-h*h-x*x);
                    return leafDepth(grove,{x,h,z},{x,h,-8.f});
                };
                const float nearSide=through(seam-.01f),farSide=through(seam+.01f);
                deepest=std::max(deepest,nearSide);
                change=std::max(change,std::abs(nearSide-farSide));
            }
            check(deepest>.1f&&change<.01f,"crown cover jumped as trunk detail changed");
        }
    }
}
void cover(const World& w) {
    stableCrown(w);
    auto m=alive(w);auto& alien=m.players[1];Vec3 shade{};
    for(const auto& a:w.land->plants)if(a.kind==Growth::Brush&&a.base.z<-244&&
        w.land->open(a.base)&&w.land->canopy(a.base)>.94f) {shade=a.base;break;}
    check(shade.z<0,"no concealed slope");
    const Vec3 a{-171.4512f,45.654503f,190.18996f},b{-167.69398f,41.437813f,197.70369f};
    check(leafDepth(w,a,b)>1.f&&w.land->clearGround(a,b)&&!lineOfSight(w,m,a,b),"unobstructed through dense foliage");
    check(leafDepth(w,a,{a.x,a.y,a.z+2})==0.f,"foliage interrupted contact");
    alien.feet=shade;
    std::array<Input,2> input{};input[1].buttons=Crouch;
    for(int i=0;i<24;++i)step(w,m,input);
    const auto first=alien.pack.shade;
    check(first>=40&&first<=50,"slow camouflage in foliage");
    auto sail=alive(w);sail.roster.sail=true;sail.players[1].feet=shade;
    for(int i=0;i<24;++i)step(w,sail,input);
    check(sail.players[1].pack.shade>first,"Sail blend advantage");
    input[1].buttons=Strike;step(w,sail,input);
    check(!sail.players[1].pack.shade,"camouflage after strike");
    input={};for(int i=0;i<24;++i)step(w,m,input);
    check(!alien.pack.shade,"standing must break camouflage");
    Hunter marksman{};marksman.pack.scoped=true;
    float base=sightRange(m,marksman);m.roster.rook=true;
    check(base>100&&sightRange(m,marksman)>base&&clawReach(m,alien)>clawReach(sail,alien),"hunter choices");
}
} // namespace
int main(int argc,char** argv) {
    try {
        auto w=readWorld(argc==2?argv[1]:"out/bin/data/station.utw");
        auto id=w.fingerprint;
        expandIsland(w);check(id!=networkId(w),"island rejects station client");
        overhead(w);prepare(w);snareForecast(w);workshop(w);bindings(w);threats(w);cover(w);duel(w);rainHall(w);highlands(w);practiceReadiness(w);practiceInventory(w);practiceDodge(w);practiceTrail(w);practiceRecovery(w);
        std::cout<<"Island opening, split, contested supply, build, craft, Rain Hall, snares, wildlife, recall, concealment, duels and wire checks passed\n";
        return 0;
    } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
