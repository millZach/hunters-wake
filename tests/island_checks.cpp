#include "undertow/field.hpp"
#include "../src/network/wire.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace undertow;
namespace {
void check(bool ok,const char* text) {if(!ok)throw std::runtime_error(text);}
Match alive(const World& w) {
    auto m=newMatch(w);
    for(auto& p:m.players)p.active=true;
    m.phase=Phase::Prepare;m.remaining=prepareTime(w);return m;
}
Vec3 ground(const World& w,float x,float z) {return {x,w.land->elevation(x,z),z};}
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
void practiceInventory(const World& w) {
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
void cover(const World& w) {
    auto m=alive(w);auto& alien=m.players[1];Vec3 shade{};
    for(const auto& a:w.land->plants)if(a.kind==Growth::Brush&&a.base.z<-244&&
        w.land->open(a.base)&&w.land->canopy(a.base)>.94f) {shade=a.base;break;}
    check(shade.z<0,"no concealed slope");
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
        prepare(w);workshop(w);bindings(w);threats(w);cover(w);duel(w);rainHall(w);highlands(w);practiceInventory(w);
        std::cout<<"Island opening, split, contested supply, build, craft, Rain Hall, snares, wildlife, recall, concealment, duels and wire checks passed\n";
        return 0;
    } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
