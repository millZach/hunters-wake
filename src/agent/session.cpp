#include "undertow/session.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <numbers>
#include <sstream>
#include <string_view>
#include <stdexcept>

namespace undertow {
namespace {
using Json=nlohmann::json;
constexpr auto radians=std::numbers::pi_v<float>/180.f;
constexpr auto format="undertow/1";
std::string hexId(std::uint64_t value) {
    std::ostringstream out;
    out<<std::hex<<std::setfill('0')<<std::setw(16)<<value;
    return out.str();
}
void checkFields(const Json& object,std::initializer_list<std::string_view> names) {
    if(!object.is_object()) throw std::invalid_argument("Expected a JSON object");
    for(auto& [key,v]:object.items())
        if(std::find(names.begin(),names.end(),key)==names.end())
            throw std::invalid_argument("Unknown field '"+key+"'");
}
float axis(const Json& object,const char* field,float fallback,float lo,float hi) {
    if(!object.contains(field)) return fallback;
    auto& value=object.at(field);
    if(!value.is_number())throw std::invalid_argument(std::string(field)+" must be a number");
    const auto f=value.get<float>();
    if(!std::isfinite(f) || f<lo || f>hi)
        throw std::invalid_argument(std::string(field)+" is out of range");
    return f;
}
Json vec(Vec3 v) { return Json::array({v.x,v.y,v.z}); }
const char* phase(Phase p) {
    switch(p) {
        case Phase::Waiting:return "waiting";case Phase::Prepare:return "prepare";
        case Phase::Hunt:return "hunt";case Phase::Result:return "result";
    }
    return "invalid";
}
Json actions() {
    return {{"sprint",int(Sprint)},{"crouch",int(Crouch)},{"interact",int(Interact)},
        {"shelter",int(Shelter)},{"focus",int(Focus)},{"jump",int(Jump)},{"ready",int(Ready)}};
}
struct Controls { Input input;bool automatic{}; };
Controls controls(const Json& s,const Hunter& p) {
    checkFields(s,{"bot","forward","strafe","yaw","pitch","buttons"});
    Controls c{};
    c.automatic=s.value("bot",false);
    if(c.automatic && s.size()>1)throw std::invalid_argument("A bot cannot also receive manual inputs");
    c.input.forward=axis(s,"forward",0,-1,1);
    c.input.strafe=axis(s,"strafe",0,-1,1);
    c.input.yaw=s.contains("yaw")?axis(s,"yaw",0,-360,360)*radians:p.yaw;
    c.input.pitch=s.contains("pitch")?axis(s,"pitch",0,-89,89)*radians:p.pitch;
    if(s.contains("buttons")) {
        static const auto buttons=actions();
        const auto& list=s.at("buttons");
        if(!list.is_array())throw std::invalid_argument("buttons must be an array of names");
        for(const auto& x:list) {
            auto key=x.get<std::string>();
            if(!buttons.contains(key)) throw std::invalid_argument("Unknown button '"+key+"'");
            c.input.buttons|=buttons.at(key).get<std::uint16_t>();
        }
    }
    return c;
}
Json snapshot(const World& w, const Match& m) {
    Json players=Json::array(),pickups=Json::array();
    for(int i=0;i<2;i++){
        const auto& p=m.players[i];
        Vec3 prospective{};
        const auto canBuild=canPlace(w,m,i,prospective);
        Vec3 view=p.feet;view.y+=p.crouched?eyeLow:eyeStanding;
        Vec3 target=m.players[1-i].feet;target.y+=m.players[1-i].crouched?eyeLow:eyeStanding;
        Json near=Json::array();
        const int pickup=nearbyPickup(w,m,i);
        if(pickup>=0)near.push_back(pickup);
        players.push_back({{"seat",i},{"role",p.role==Role::Cyborg?"cyborg":"alien"},
            {"feet",vec(p.feet)},{"velocity",vec(p.velocity)},{"eye",vec(view)},
            {"yaw",p.yaw/radians},{"pitch",p.pitch/radians},{"grounded",p.grounded},{"crouched",p.crouched},
            {"carrying",p.carrying},{"shelter",p.deployed?vec(p.shelter):Json(nullptr)},
            {"can_place",canBuild},{"placement",canBuild?vec(prospective):Json(nullptr)},
            {"splashing",p.splashing},{"focus",p.focus},{"ready",p.ready},{"nearby",near},
            {"sees_other_eye",lineOfSight(w,m,view,target)}});
    }
    for(int i=0;i<3;i++) pickups.push_back({{"id",i},{"feet",vec(w.pickups[i])},{"owner",int(m.pickupOwner[i])}});
    Json result={{"tick",m.tick},{"round",m.round},{"remaining",m.remaining},{"phase",phase(m.phase)},
        {"water",m.water},{"winner",int(m.winner)},{"score",m.score},{"players",players},{"pickups",pickups}};
    std::uint64_t h=w.fingerprint;
    for(unsigned char c:result.dump()) {h^=c;h*=1099511628211ull;}
    result["digest"]=hexId(h);
    return result;
}
Json level(const World& w) {
    Json boxes=Json::array();
    for(auto& b:w.solids) boxes.push_back({{"lo",vec(b.lo)},{"hi",vec(b.hi)},
         {"kind",b.shape==Shape::Solid?"box":"ramp"},{"climb",b.climb}});
    return {{"name","Tide Station"},{"divide_z",w.divideZ},{"colliders",boxes},
        {"spawns",Json::array({vec(w.spawns[0].feet),vec(w.spawns[1].feet)})},
        {"ramp_axes","+1 east, -1 west, +2 south, -2 north"}};
}
Json info(){
    return {{"commands",{"describe","map","reset","observe","step","expect"}},
        {"ticks_per_second",tickRate},{"prepare_ticks",prepTicks},{"hunt_ticks",huntTicks},
        {"coordinates","metres [x,y,z], +Y up, zero yaw faces -Z, positive yaw turns right, pitch up is positive"},
        {"inputs",{{"yaw","absolute degrees, -360 to 360"},{"pitch","absolute degrees, -89 to 89"},
            {"forward","-1 to 1"},{"strafe","-1 to 1, positive right"},{"buttons",actions()},
            {"bot","true delegates the seat to the practice policy"}}},
        {"step","1 to 18000 ticks. Missing inputs stop movement and preserve view. Interact, shelter, jump and ready pulse once."},
        {"state",{{"remaining","ticks in phase"},{"water","surface elevation in metres"},
            {"winner","seat, or -1 for a draw or unfinished round"},{"nearby","nearest reachable supply ID, or []"},
            {"digest","same-build fingerprint of this map and observable state"}}},
        {"expect",{{"op","expect"},{"path","/players/0/carrying"},{"equals",true}}},
        {"example",{{"op","step"},{"ticks",60},{"p0",{{"forward",1}}},{"p1",{{"bot",true}}}}}};
}
} // namespace

Session::Session(const World& w):world(w){reset();}
void Session::reset(){
    state=newMatch(world);state.players[0].active=state.players[1].active=true;
    state.phase=Phase::Prepare;state.remaining=prepTicks;
}
std::string Session::execute(std::string_view line) {
    if(line.size()>65536)throw std::invalid_argument("JSON command exceeds 64 KiB");
    auto j=Json::parse(line);
    const auto op=j.at("op").get<std::string>();
    Json out={{"protocol",format},{"ok",true},{"op",op},{"map_id",hexId(world.fingerprint)}};
    if(j.contains("id"))out["id"]=j.at("id");
    if(op=="step"){
        checkFields(j,{"op","id","ticks","p0","p1"});
        if(j.contains("ticks")&&!j.at("ticks").is_number_integer())
            throw std::invalid_argument("ticks must be an integer");
        const auto count=axis(j,"ticks",1,1,18000);
        std::array<Controls,2> inputs{
            controls(j.value("p0",Json::object()),state.players[0]),
            controls(j.value("p1",Json::object()),state.players[1])};
        auto m=state;
        Json events=Json::array();
        for(int t=0;t<int(count);t++){
            std::array<Input,2> commands;
            for(int i=0;i<2;i++){
                auto& u=commands[i];
                u=inputs[i].automatic?practiceInput(world,m,i):inputs[i].input;
                if(t&&!inputs[i].automatic)u.buttons&=~(Interact|Shelter|Jump|Ready);
                u.seq=m.tick+1;
            }
            const auto old=m;
            step(world,m,commands);
            if(old.phase!=m.phase) {
                Json event={{"tick",m.tick},{"phase",phase(m.phase)},{"round",m.round}};
                if(m.phase==Phase::Result) {
                    event["winner"]=int(m.winner);
                    event["score"]=m.score;
                    event["reason"]=m.winner<0?"timeout":m.players[m.winner].role==Role::Alien?"contact":"focus";
                }
                events.push_back(event);
            }
            for(int i=0;i<2;i++){
                if(!old.players[i].carrying&&m.players[i].carrying)events.push_back({{"tick",m.tick},{"seat",i},{"action","pickup"}});
                if(!old.players[i].deployed&&m.players[i].deployed)events.push_back({{"tick",m.tick},{"seat",i},{"action","shelter"}});
            }
        }
        state=m;out["events"]=events;
    } else if(op=="expect"){
        checkFields(j,{"op","id","path","equals","tolerance"});
        const auto snap=snapshot(world,state);
        auto path=j.at("path").get<std::string>();
        Json::json_pointer ptr(path);
        const auto& expected=j.at("equals");
        const bool exists=snap.contains(ptr);
        bool same=exists && snap.at(ptr)==expected;
        if(j.contains("tolerance")) {
            const auto& tol=j.at("tolerance");
            if(!tol.is_number() || tol.get<double>()<0 || !expected.is_number())
                throw std::invalid_argument("Numeric expectations require a non-negative tolerance");
            same=exists && snap.at(ptr).is_number() &&
                std::abs(snap.at(ptr).get<double>()-expected.get<double>())<=tol.get<double>();
        }
        if(!same)
            throw std::runtime_error("Expectation failed at "+path+" on tick "+std::to_string(state.tick)+
                " (expected "+expected.dump()+(j.contains("tolerance")?" +/- "+j.at("tolerance").dump():"")+
                ", observed "+(exists?snap.at(ptr).dump():"missing")+")");
    } else {
        checkFields(j,{"op","id"});
        if(op=="describe")out["capabilities"]=info();
        else if(op=="reset")reset();
        else if(op=="map")out["map"]=level(world);
        else if(op!="observe")throw std::invalid_argument("Unknown op. Send {\"op\":\"describe\"}.");
    }
    out["state"]=snapshot(world,state);
    return out.dump();
}
void Session::replay(std::istream& in){
    std::string line;std::size_t n=0,commands=0;
    while(std::getline(in,line)) {
        ++n;if(line.find_first_not_of(" \t\r")==line.npos)continue;
        try{execute(line);++commands;}
        catch(const std::exception& e){throw std::runtime_error("Replay line "+std::to_string(n)+": "+e.what());}
    }
    if(in.bad()||!commands)throw std::runtime_error("Empty or unreadable replay");
}
} // namespace undertow
