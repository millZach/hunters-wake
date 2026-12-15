#include "undertow/session.hpp"
#include "undertow/field.hpp"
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
constexpr std::array tactics{"auto","stalk","rush","flank","ambush"};
constexpr std::array levels{"relaxed","standard","veteran"};
constexpr std::array spares{"auto","none","lure","seals"};
constexpr std::array bonds{"auto","none","evolve","shroud"};
template<std::size_t N> unsigned option(const Json& j,const char* name,int seat,
                                       const std::array<const char*,N>& values,unsigned fallback) {
    if(!j.contains(name))return fallback;
    const auto& pair=j.at(name);
    if(!pair.is_array() || pair.size()!=2 || !pair[seat].is_string())
        throw std::invalid_argument(std::string(name)+" expects one name per seat");
    const auto index=std::find(values.begin(),values.end(),pair[seat].get<std::string>());
    if(index==values.end())throw std::invalid_argument(std::string("Unknown ")+name+" value");
    return unsigned(index-values.begin());
}
Json startCommand(std::uint32_t tick,bool swapped,Roster roster) {
    Json j={{"op","reset"},{"tick",tick},{"swapped",swapped}};
    if(roster.rook||roster.sail)j["roster"]={roster.id(Role::Cyborg),roster.id(Role::Alien)};
    return j;
}
Json actions() {
    return {{"sprint",int(Sprint)},{"crouch",int(Crouch)},{"interact",int(Interact)},
        {"shelter",int(Shelter)},{"focus",int(Focus)},{"jump",int(Jump)},{"ready",int(Ready)},{"strike",int(Strike)},
        {"scope",int(Scope)},{"mend",int(Mend)},{"ward",int(Ward)},{"bind",int(Bind)},
        {"decoy",int(Decoy)},{"evolve",int(Evolve)},{"shroud",int(Shroud)}};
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
Input recorded(const Json& row) {
    if(!row.is_array() || (row.size()!=5 && row.size()!=6))
        throw std::invalid_argument("Expected five fields and an optional view tick per recorded seat");
    if(row.size()==6 && (!row[5].is_number_integer() || row[5]<0 || row[5]>4294967295ull))
        throw std::invalid_argument("Invalid recorded view tick");
    for(int i=0;i<4;++i)
        if(!row[i].is_number() || !std::isfinite(row[i].get<float>()) || std::abs(row[i].get<float>())>1e6f)
            throw std::invalid_argument("Invalid recorded axis");
    if(!row[4].is_number_integer() || row[4]<0 || row[4]>actionMask)
        throw std::invalid_argument("Invalid recorded button mask");
    return {0,row[0].get<float>(),row[1].get<float>(),row[2].get<float>(),row[3].get<float>(),
            row[4].get<std::uint16_t>(),row.size()==6?row[5].get<std::uint32_t>():0u};
}
void fieldState(const World& w,const Match& m,Json& result) {
    Json used=Json::array(),bears=Json::array(),walls=Json::array(),rings=Json::array();
    for(unsigned i=0;i<cacheCount;++i)if(m.field.collected(i))used.push_back(i);
    for(unsigned i=0;i<herdSize;++i) {
        const auto& b=m.field.bears[i];
        bears.push_back({{"id",i},{"feet",vec(b.feet)},{"yaw",b.yaw/radians},{"health",b.health},
            {"guard",isGloam(i)},{"species",isGloam(i)?"gloam":"ratchet"},
            {"stride",b.stride},{"target",int(b.target)},{"windup",b.warn},
            {"recovery",b.rest},{"snared",b.bound},{"recoil",b.recoil},{"looted",b.claimed}});
    }
    for(int i=0;i<2;++i) {
        const auto& p=m.players[i];
        const auto& k=p.pack;
        auto& out=result["players"][i];
        auto& other=m.players[1-i];
        const auto range=std::hypot(p.feet.x-other.feet.x,p.feet.z-other.feet.z);
        const bool alien=p.role==Role::Alien;
        const auto visible=m.phase==Phase::Hunt&&!veiled(other)&&!other.escape&&out["sees_other_eye"].get<bool>()&&
            range<=(alien?72.f:sightRange(m,p))&&
            range<=(alien?72.f:sightRange(m,p))*(1.f-.95f*concealment(other))+2.1f;
        out["hunter"]=m.roster.id(p.role);
        out["health"]=k.health;
        out["water_depth_m"]=std::max(0.f,Island::waterAt(p.feet,m.water)-p.feet.y);
        out["satchel"]={{"wood",k.goods[0]},{"fibre",k.goods[1]},{"glass",k.goods[2]}};
        out["field"]={{"shade",k.shade},{"cover",w.land->canopy(p.feet)},{"cooldown",k.cooldown},
            {"wound",k.wound},{"hit",k.hit},{"snared",k.snared},{"scoped",k.scoped},
            {"upgraded",k.bonded()},{"bond",k.empowered()?"evolve":k.hushed()?"shroud":"none"},
            {"event",eventName(k.event)},{"event_ticks",k.eventTime},
            {"event_id",k.serial},{"gathered",k.harvests},{"crafted",k.crafted},{"bears_defeated",k.defeated},
            {"target",int(k.target)},{"camp",atCamp(w,m,i)},{"sees_rival",visible},
            {"range_m",alien?clawReach(m,p):sightRange(m,p)}};
        for(const auto& recipe:recipes) {
            Vec3 pt{};auto why=craftCheck(w,m,i,recipe,pt);
            out["craft"][recipe.id]={{"available",why==FieldEvent::None},{"reason",eventName(why)}};
            if(why==FieldEvent::None&&(recipe.action&(Ward|Bind|Shelter)))out["craft"][recipe.id]["at"]=vec(pt);
        }
        for(auto& a:m.field.walls[i])if(a.active)walls.push_back({{"at",vec(a.at)},{"owner",i}});
        for(auto& a:m.field.rings[i])if(a.active)rings.push_back({{"at",vec(a.at)},{"owner",i}});
    }
    for(unsigned i=0;i<supplyCount;++i)result["pickups"][i]["id"]=cacheCount+i;
    result["island"]={{"rain",rainfall(m)},{"depleted",used},{"shorebears",bears},{"barricades",walls},{"snares",rings}};
}
enum class Labels { Current, BeforeRatchet, BeforeGloam };
Json snapshot(const World& w,const Match& m,Labels labels=Labels::Current) {
    Json players=Json::array(),pickups=Json::array();
    for(int i=0;i<2;i++){
        const auto& p=m.players[i];
        Vec3 prospective{};
        const auto canBuild=canPlace(w,m,i,prospective);
        Vec3 view=bodyOrigin(p);view.y+=p.crouched?eyeLow:eyeStanding;
        Vec3 target=bodyOrigin(m.players[1-i]);target.y+=m.players[1-i].crouched?eyeLow:eyeStanding;
        Json near=Json::array();
        Vec3 ledge{};
        const bool canClimb=vaultTarget(w,m,i,p,ledge);
        const int pickup=nearbyPickup(w,m,i);
        if(pickup>=0)near.push_back(pickup);
        players.push_back({{"seat",i},{"role",p.role==Role::Cyborg?"cyborg":"alien"},
            {"feet",vec(p.feet)},{"velocity",vec(p.velocity)},{"eye",vec(view)},
            {"yaw",p.yaw/radians},{"pitch",p.pitch/radians},{"grounded",p.grounded},{"crouched",p.crouched},
            {"carrying",p.carrying},{"shelter",p.deployed?vec(p.shelter):Json(nullptr)},
            {"lure_ready",hasLure(p)},{"lure_ticks",p.lure},{"lure_spent",p.spare==Spare::Lure},
            {"lure_origin",p.lure?vec(p.lureOrigin):Json(nullptr)},{"on_beacon",onBeacon(w,p)},
            {"can_place",canBuild},{"placement",canBuild?vec(prospective):Json(nullptr)},
            {"splashing",p.splashing},{"focus",p.focus},{"focus_grace",p.grace},{"aiming",p.aiming},
            {"veil_ticks",std::max(0,int(p.pulse)-veilCycle+veilDuration)},
            {"recovery_ticks",std::max(0,int(p.pulse)-veilCycle+veilDuration+veilRecovery)},
            {"vault_ticks",p.vault},{"vault_start",p.vault?vec(p.vaultFrom):Json(nullptr)},
            {"landing",p.vault?vec(p.vaultTo):canClimb?vec(ledge):Json(nullptr)},{"can_vault",canClimb},
            {"sidestep_cooldown",p.burst},{"sidestepping",sidestepping(p)},{"side_held",p.sideHeld},
            {"reach_ticks",p.reachAge},{"pulse_cooldown",p.pulse},{"recalled",p.recalled},{"escape_ticks",p.escape},
            {"can_tag",p.role==Role::Alien && m.phase==Phase::Hunt && !recovering(p) && !p.vault &&
                !p.escape && !m.players[1-i].escape},{"ready",p.ready},{"nearby",near},
            {"sees_other_eye",lineOfSight(w,m,view,target)}});
        // Hash persistent equipment state only when it exists. Older
        // recordings never used that cell and keep their original hashes.
        if(p.spare==Spare::Seals)players.back()["seal_ticks"]=p.seals;
    }
    for(unsigned i=0;i<supplyCount;i++) pickups.push_back({{"id",i},{"feet",vec(w.pickups[i])},{"owner",int(m.pickupOwner[i])}});
    Json result={{"tick",m.tick},{"round",m.round},{"remaining",m.remaining},{"phase",phase(m.phase)},
        {"beacon_active",beaconActive(m)},{"control_ticks",m.control},{"outcome",outcomeName(m.outcome)},
        {"water",m.water},{"winner",int(m.winner)},{"score",m.score},{"players",players},{"pickups",pickups}};
    if(w.land)fieldState(w,m,result);
    // Preserve old recordings with shorebear labels or only a guard flag.
    // Keep every position, timer and input-derived field in the comparison.
    if(w.land && labels==Labels::BeforeRatchet) {
        for(auto& animal:result["island"]["shorebears"])
            if(!animal.at("guard").get<bool>())animal["species"]="shorebear";
    } else if(w.land && labels==Labels::BeforeGloam) {
        for(auto& animal:result["island"]["shorebears"])animal.erase("species");
        for(int seat=0;seat<2;++seat) {
            auto& name=result["players"][seat]["field"]["event"];
            if(m.players[seat].pack.event==FieldEvent::Wildlife)name="Shorebear struck";
            if(m.players[seat].pack.event==FieldEvent::Defeated)name="Shorebear down";
        }
    }
    // Cosmetics must not invalidate a deterministic physics recording.
    std::uint64_t h=w.mapId;
    for(unsigned char c:result.dump()) {h^=c;h*=1099511628211ull;}
    result["digest"]=hexId(h);
    // Keep recorded digests stable. The original can_tag slot in a hash
    // described availability alone. Project the actual reach on a copy so
    // the published prediction follows the same geometry and timing as play.
    for(int seat=0;seat<2;++seat) {
        auto& player=result["players"][seat];
        const auto& p=m.players[seat];
        player["hunter"]=m.roster.id(p.role);
        player["can_fit_seals"]=canFitSeals(w,m,seat);
        player["seals_fitted"]=p.spare==Spare::Seals;
        player["seal_ticks"]=p.seals;
        player["quiet_wading"]=quietWading(m,p);
        player["swipe_ticks"]=p.swipe;
        player["strike_held"]=p.strikeHeld;
        player["tag_available"]=player.at("can_tag");
        auto pose=m.players[seat];
        const bool mantle=pose.role==Role::Alien;
        if(w.land) {
            player["field"]["tracking_warning"]=focusWarning(m,m.players[1-seat])>0;
            player["can_reach"]=canStrikeRival(w,m,seat,false);
            player["can_tag"]=canStrikeRival(w,m,seat,true);
            player["tag_available"]=player["tag_available"].get<bool>()&&!p.pack.cooldown;
            continue;
        }
        player["can_tag"]=mantle&&advanceReach(w,m,pose,m.players[1-seat],true);
        player["can_reach"]=mantle&&pose.reachAge>0;
    }
    // Derived event clock, intentionally outside the replay hash.
    result["hunt_elapsed"]=m.huntElapsed;
    result["focus_view_age"]=m.sightAge;
    return result;
}
Json level(const World& w) {
    Json boxes=Json::array();
    for(auto& b:w.solids) boxes.push_back({{"lo",vec(b.lo)},{"hi",vec(b.hi)},
         {"kind",b.shape==Shape::Solid?"box":b.shape==Shape::OpenRail?"open_rail":"ramp"},{"climb",b.climb}});
    Json map={{"name",w.land?"Wild Island":"Tide Station"},{"divide_z",w.divideZ},{"beacon",vec(w.beacon)},{"colliders",boxes},
        {"spawns",Json::array({vec(w.spawns[0].feet),vec(w.spawns[1].feet)})},
        {"ramp_axes","+1 east, -1 west, +2 south, -2 north"}};
    if(w.land) {
        const auto& s=*w.land;
        const auto trees=std::count_if(s.plants.begin(),s.plants.end(),[](auto p){return p.kind<=Growth::Snag;});
        map["bounds_m"]={Island::width,Island::length};
        map["dry_area_m2"]=s.dryArea;
        map["open_area_m2"]=s.usableArea;
        map["trees"]=trees;
        map["camps"]={vec(s.camps[0]),vec(s.camps[1])};
        map["creek"]=Json::array();
        for(int x=-120;x<=40;x+=8) {
            const auto [z,level,half]=Island::runoff(float(x));
            map["creek"].push_back({{"surface",vec({float(x),level,z})},{"width_m",2*half}});
        }
        map["summit_m"]=*std::max_element(s.ground.begin(),s.ground.end());
        map["reserve_m"]=splitZone;
        auto& hall=map["rain_hall"];
        hall={{"pool",vec(Island::pool)},{"radius_m",2.48f},{"cache",cacheCount-2},{"approach",Json::array()}};
        for(auto p:std::array<Vec3,5>{{{-19.4f,0,6.6f},{-24.6f,0,6.6f},{-33.85f,0,8.73f},
                                       {-43.1f,0,6.6f},{-47.9f,0,6.6f}}}) {
            p.y=s.elevation(p.x,p.z);hall["approach"].push_back(vec(p));
        }
        map["dens"]=Json::array();
        for(auto p:s.dens)map["dens"].push_back(vec(p));
        map["caches"]=Json::array();
        for(const auto& q:s.caches)map["caches"].push_back({{"id",map["caches"].size()},{"feet",vec(q.feet)},
            {"material",q.type==Material::Wood?"wood":q.type==Material::Fibre?"fibre":"glass"},{"amount",q.amount}});
    }
    return map;
}
// Sample just the requested patch. A forest-wide obstacle list made every
// observation expensive even for agents interested in a single crossing.
Json survey(const World& w,const Match& m,const Json& args) {
    checkFields(args,{"op","id","seat","radius","step_m","center_xz","goal_xz"});
    if(!w.land)throw std::invalid_argument("survey requires --island");
    auto integer=[&](const char* field,int fallback,int lo,int hi) {
        if(!args.contains(field))return fallback;
        const auto& x=args.at(field);
        if(!x.is_number_integer()||x<lo||x>hi)
            throw std::invalid_argument(std::string(field)+" must be an integer in "+
                                        std::to_string(lo)+".."+std::to_string(hi));
        return x.get<int>();
    };
    const auto& island=*w.land;
    const int seat=integer("seat",0,0,1),radius=integer("radius",6,1,16);
    const float step=axis(args,"step_m",1.f,.25f,3.f);
    auto point=[&](const char* field) {
        const auto& a=args.at(field);
        if(!a.is_array()||a.size()!=2||!a[0].is_number()||!a[1].is_number())
            throw std::invalid_argument(std::string(field)+" must be [x,z] in metres");
        Vec3 p{a[0].get<float>(),0,a[1].get<float>()};
        if(!(std::abs(p.x)<=-Island::minX&&std::abs(p.z)<=-Island::minZ))
            throw std::invalid_argument(std::string(field)+" is outside Wild Island");
        return p;
    };
    const auto feet=m.players[seat].feet;
    const auto center=args.contains("center_xz")?point("center_xz"):feet;
    const float reach=radius*step;
    Json patch={{"seat",seat},{"tick",m.tick},{"step_m",step},{"center_xz",{center.x,center.z}},
                {"origin_xz",{center.x-reach,center.z-reach}},
                {"rows",Json::array()},{"height_cm",Json::array()},{"cover_pct",Json::array()},
                {"obstacles",Json::array()}};
    for(int j=-radius;j<=radius;++j) {
        std::string cells;
        auto heights=Json::array(),shade=Json::array();
        for(int i=-radius;i<=radius;++i) {
            Vec3 p{center.x+i*step,0,center.z+j*step};
            bool clear=islandFooting(w,m,seat,p);
            bool wet=p.y<Island::waterAt(p,m.water);
            cells+=clear?(wet?'~':'.'):'#';
            heights.push_back(int(std::round(p.y*100)));
            shade.push_back(int(std::round(island.canopy(p)*100)));
        }
        patch["rows"].push_back(cells);
        patch["height_cm"].push_back(std::move(heights));
        patch["cover_pct"].push_back(std::move(shade));
    }
    std::vector<unsigned> ids;
    island.nearby(center,reach,reach,[&](const Island::Cell& cell) {
        ids.insert(ids.end(),cell.solids.begin(),cell.solids.end());
    });
    std::sort(ids.begin(),ids.end());
    ids.erase(std::unique(ids.begin(),ids.end()),ids.end());
    for(auto id:ids) {
        const auto& b=island.trunks[id];
        if(b.hi.x<center.x-reach||b.lo.x>center.x+reach||b.hi.z<center.z-reach||b.lo.z>center.z+reach)continue;
        patch["obstacles"].push_back({{"id",id},{"lo",vec(b.lo)},{"hi",vec(b.hi)}});
    }
    if(args.contains("goal_xz")) {
        const auto goal=point("goal_xz");
        const auto route=islandTrail(w,m,seat,goal);
        auto& r=patch["route"];
        r={{"goal_xz",{goal.x,goal.z}},{"from",vec(feet)},{"points",Json::array()}};
        for(auto p:route.points)r["points"].push_back(vec(p));
        const auto end=route.points.empty()?feet:route.points.back();
        const auto remaining=std::hypot(end.x-goal.x,end.z-goal.z);
        r["remaining_m"]=remaining;
        r["status"]=route.restricted?"restricted":remaining<.005f?"complete":
                    route.points.empty()?"blocked":"partial";
        if(!route.points.empty()) {
            const auto next=route.points.front();
            r["yaw_deg"]=std::atan2(next.x-feet.x,feet.z-next.z)/radians;
        }
    }
    return patch;
}
Json info(const World& world){
    Json options={{"commands",{"describe","map","reset","observe","step","expect","frames"}},
        {"ticks_per_second",tickRate},{"prepare_ticks",prepareTime(world)},{"hunt_ticks",huntTime(world)},
        {"flood_ticks",world.land?360*tickRate:floodTicks},{"beacon_ticks",beaconTicks},{"beacon_radius_m",beaconRadius},
        {"beacon_open_tick",huntTime(world)-beaconTicks},{"beacon_goal_ticks",beaconGoal},
        {"coordinates","metres [x,y,z], +Y up, zero yaw faces -Z, positive yaw turns right, pitch up is positive"},
        {"inputs",{{"yaw","absolute degrees, -360 to 360"},{"pitch","absolute degrees, -89 to 89"},
            {"forward","-1 to 1"},{"strafe","-1 to 1, positive right"},{"buttons",actions()},
            {"bot","true delegates the seat to the practice policy"}}},
        {"role_rules",{{"cyborg","Hold focus on a visible opponent. Cover or a mantle pulse breaks the track."},
            {"alien","Tap strike when facing a nearby rival, or hold through the approach. Focus pulses and delays contact."},
            {"shelter","One recall to the shelter on first tag. Neither hunter can tag during escape. The returning hunter cannot earn control until it ends."},
            {"lure","After building, take another cell. During the hunt use shelter on the ground to leave a footstep lure."},
            {"lure_ticks",lureTicks},{"lure_delay",lureDelay},
            {"seals","Face your shelter with a spare cell. Use interact to fit tide seals instead of a lure. Only noisy wading spends charge."},
            {"seal_ticks",sealTicks},
            {"beacon","The upper beacon opens 45 seconds into the hunt. Accumulate 7 seconds alone on it to win. At timeout compare ticks, then tags."},
            {"ready","With both shelters built, both players can ready to open early. Ready at result swaps roles."},
            {"vault","Jump while moving forward into low cargo. The landing must be clear."},
            {"vault_ticks",vaultTicks},{"sidestep_ticks",sidestepTicks},{"sidestep_cycle",sidestepCycle},
            {"sidestep","With Kestrel, sprint sideways without focus, then release to rearm."},
            {"swipe_ticks",swipeTicks},{"reach_ticks",reachTicks},{"reach_start_m",reachStart},{"contact_range_m",contactRange},
            {"escape_ticks",escapeWindow},{"focus_range_m",focusRange},{"focus_ticks",focusDuration},{"max_view_age",maxViewAge},{"jitter_grace_ticks",focusGrace},
            {"pulse_ticks",veilDuration},{"recovery_ticks",veilRecovery},{"cooldown_ticks",veilCycle}}},
        {"practice",{{"tactics",tactics},{"levels",levels},{"spares",spares},
            {"preparation","Optional two-seat spares array. Bots must collect each cell and return to fit seals before release."},
            {"delay_ticks","0 = current. 1..24 = both pilots see that many ticks ago, sampled at 30 Hz. No packet loss."},
            {"example",{{"op","reset"},{"seed",32},{"swapped",true},{"tactics",{"flank","ambush"}},
                        {"levels",{"standard","veteran"}},{"spares",{"auto","seals"}}}}}},
        {"frames","Raw authoritative inputs from --record. Preserve the map ID, start tick and digest assertions."},
        {"reset","roster is [kestrel or rook, mantle or sail], always in role order. Optional uint32 seed selects repeatable practice decisions. swapped=true exchanges starting roles. tick sets a recording origin."},
        {"step","1 to 18000 ticks. until=result stops on the first result. Missing inputs stop movement and preserve view. Interact, shelter, jump and ready pulse once."},
        {"state",{{"remaining","ticks in phase"},{"water","surface elevation in metres"},
            {"winner","seat, or -1 for a draw or unfinished round"},{"nearby","nearest reachable supply ID, or []"},
            {"tag_available","Mantle is free of recovery, vault and escape restrictions in a hunt. Ignores the target geometry."},
            {"can_reach","A strike can start or continue the reach at these poses."},
            {"can_tag","A strike on the next tick would score at the current poses and cooldowns, including facing, cover, height, distance and wind-up."},
            {"digest","same-simulation fingerprint of the playable map and observable state"}}},
        {"expect",{{"op","expect"},{"path","/players/0/carrying"},{"equals",true}}},
        {"example",{{"op","step"},{"ticks",60},{"p0",{{"forward",1}}},{"p1",{{"bot",true}}}}}};
    if(world.land) {
        options["commands"].push_back("survey");
        options["survey"]={
            {"example",{{"op","survey"},{"seat",0},{"radius",6},{"step_m",1},{"goal_xz",{0,0}}}},
            {"coordinates","Metres. Center defaults to seat feet. Optional center_xz and goal_xz are [x,z]. Radius 1..16 cells, step_m 0.25..3."},
            {"grid","Rows run south (+Z), columns east (+X) from origin_xz. . open, ~ wading, # blocked or restricted. Height in cm and canopy cover in percent. Obstacles include local tree, rock and camp boxes."},
            {"route","Optional outdoor route from the seat to goal_xz. Walk towards the first point with yaw_deg and survey again after moving. Partial means a local segment. Restricted means preparation. For both station floors use map.colliders."}};
        auto& rules=options["role_rules"];
        for(auto key:{"seals","seal_ticks","focus_range_m","focus_ticks","contact_range_m","reach_start_m","jitter_grace_ticks"})
            rules.erase(key);
        rules["sight"]="Use players[].field.range_m for current range or reach. Weather, zoom and a tideglass bond change it.";
        rules["supplies"]="Every recipe spends the listed amounts once. Inspect craft[action].available and .reason before building.";
        rules["contact"]="An uninterrupted strike takes 13 ticks. The cyborg has slower focus inside 10 metres. Cover or pulse breaks a track.";
        rules["sidestep"]="Cyborg, sprint sideways without focus. Release before the next dodge.";
        options["practice"].erase("spares");
        options["practice"]["example"].erase("spares");
        options["practice"]["preparation"]="Set full_prep to suppress the early ready action. Both must still earn their resources.";
        options["practice"]["bonds"]=bonds;
        options["practice"]["example"]["bonds"]={"evolve","shroud"};
        options["state"]["tag_available"]="Alien is free of cooldown, recovery, vault and escape restrictions in a hunt.";
        options["state"]["can_tag"]="A strike at the current poses would land on the rival next tick. A hit can remove health, consume a shelter or end the hunt.";
        options["state"]["field"]="Target -1 means none, 0 to 5 are Ratchets, 6 to 9 are Gloams, 10 is the rival. Times are ticks, health and shade use 0..100.";
        options["step"]="1 to 18000 ticks. until=result stops on the first result. Craft, interact, jump and ready pulse once per step.";
        rules["cyborg"]="Hold focus to charge. Scope extends range. Each hit has a cooldown. Rook projects farther. Kestrel sidesteps sooner.";
        rules["alien"]="Strike at close range, focus pulses. Crouch in foliage for camouflage. Sail blends sooner and creeps faster. Mantle has more reach and resists damage.";
        rules["bonds"]="At camp, shelter or the Rain Hall pool choose one bond for this hunt. Evolve improves reach and power. Shroud shortens the evasive cooldown. It gives cyborgs quiet steps and a delayed focus cue while crouched, or carries alien camouflage across gaps.";
        rules["shelter"]="One reserve life at a crafted shelter. Open the hunt early by readying after both hunters have built one.";
        rules["lure"]="Decoy spends one fibre to draw nearby predators away.";
        rules["beacon"]="The centre deck opens for control in the final 75 seconds. Hold for seven uncontested seconds.";
        rules["wildlife"]="Active in both phases. Target -1 patrols, -2 pursues a lure. A windup precedes damage. Downed bears yield fibre.";
        rules["harvest"]="Use interact once per pickup. Map cache IDs 0..111, station glass 112..116, predators 117..126. Hand actions pulse once per step.";
        options["recipes"]=Json::array();
        for(auto& r:recipes)options["recipes"].push_back({{"action",r.id},{"camp",r.atCamp},
            {"wood",r.cost[0]},{"fibre",r.cost[1]},{"glass",r.cost[2]},
            {"cyborg",craftLabel(r,Role::Cyborg)},{"alien",craftLabel(r,Role::Alien)}});
        options["expect"]={{"op","expect"},{"path","/players/0/health"},{"equals",100}};
    } else for(auto name:{"scope","mend","ward","bind","decoy","evolve","shroud"})options["inputs"]["buttons"].erase(name);
    return options;
}
} // namespace

std::string encodeRecording(const World& w,const Match& end,const std::vector<FrameInputs>& inputs,bool first) {
    if(inputs.empty() || inputs.size()>tickRate)throw std::invalid_argument("Invalid recording block");
    const auto start=end.tick-std::uint32_t(inputs.size());
    Json frames=Json::array();
    for(const auto& frame:inputs) {
        Json pair=Json::array();
        for(const auto& u:frame) {
            auto row=Json::array({u.forward,u.strafe,u.yaw,u.pitch,u.buttons});
            if(u.viewTick)row.push_back(u.viewTick);
            pair.push_back(std::move(row));
        }
        frames.push_back(std::move(pair));
    }
    std::string out;
    if(first)out=startCommand(start,(end.players[0].role==Role::Alien)!=(end.round%2==0),end.roster).dump()+"\n";
    out+=Json{{"op","frames"},{"manual_strike",true},{"map_id",hexId(w.mapId)},{"start",start},{"inputs",std::move(frames)}}.dump()+"\n";
    out+=Json{{"op","expect"},{"path","/digest"},{"equals",snapshot(w,end).at("digest")}}.dump()+"\n";
    return out;
}
Session::Session(const World& w):world(w){reset();}
void Session::reset(std::uint32_t variation){
    seed=variation;history.clear();cursor=available=0;
    for(auto& bot:pilots)bot.reset(seed);
    state=newMatch(world);state.players[0].active=state.players[1].active=true;
    state.phase=Phase::Prepare;state.remaining=prepareTime(world);
}
std::string Session::execute(std::string_view line,std::ostream* frozen) {
    if(line.size()>65536)throw std::invalid_argument("JSON command exceeds 64 KiB");
    auto j=Json::parse(line);
    const auto op=j.at("op").get<std::string>();
    Json out={{"protocol",format},{"ok",true},{"op",op},{"map_id",hexId(world.mapId)},{"content_id",hexId(world.fingerprint)}};
    if(j.contains("id"))out["id"]=j.at("id");
    if(op=="step" || op=="frames"){
        const bool replayBlock=op=="frames";
        std::vector<FrameInputs> frames;
        bool automaticReach=false;
        if(replayBlock) {
            checkFields(j,{"op","id","start","map_id","inputs","manual_strike"});
            // Old recordings used contact alone to start every reach.
            if(j.contains("manual_strike") && !j.at("manual_strike").is_boolean())
                throw std::invalid_argument("manual_strike must be a boolean");
            automaticReach=!j.value("manual_strike",false);
            if(j.at("map_id")!=hexId(world.mapId))throw std::invalid_argument("Recording requires a different map");
            if(!j.at("start").is_number_integer() || j.at("start")!=state.tick)
                throw std::invalid_argument("Recording block is out of sequence");
            const auto& list=j.at("inputs");
            if(!list.is_array() || list.empty() || list.size()>tickRate)
                throw std::invalid_argument("Expected 1..60 input pairs");
            for(const auto& pair:list) {
                if(!pair.is_array() || pair.size()!=2)throw std::invalid_argument("Expected two recorded seats");
                frames.push_back({recorded(pair.at(0)),recorded(pair.at(1))});
            }
        } else checkFields(j,{"op","id","ticks","p0","p1","until"});
        if(j.contains("until") && j.at("until")!="result")throw std::invalid_argument("until expects result");
        const bool until=j.contains("until");
        if(j.contains("ticks")&&!j.at("ticks").is_number_integer())
            throw std::invalid_argument("ticks must be an integer");
        const auto count=replayBlock?int(frames.size()):int(axis(j,"ticks",1,1,18000));
        std::array<Controls,2> inputs{
            controls(j.value("p0",Json::object()),state.players[0]),
            controls(j.value("p1",Json::object()),state.players[1])};
        auto m=state;
        std::vector<FrameInputs> block;
        Json events=Json::array();
        for(int t=0;t<int(count) && !(until && m.phase==Phase::Result);t++){
            std::array<Input,2> commands;
            // Only the pilot's information is old. Movement and interaction
            // still resolve against the current, authoritative simulation.
            const Match* seen=&m;
            if(!history.empty()) {
                history[cursor]=m;
                const std::size_t lag=history.size()-2;
                const std::size_t age=std::min(available,lag+((m.tick-lag)&1u));
                seen=&history[(cursor+history.size()-age)%history.size()];
                cursor=(cursor+1)%history.size();
                available=std::min(available+1,history.size()-1);
            }
            for(int i=0;i<2;i++){
                auto& u=commands[i];
                if(replayBlock) {
                    u=frames[t][i];
                    if(automaticReach && m.phase==Phase::Hunt && m.players[i].role==Role::Alien)
                        u.buttons|=Strike;
                } else {
                    if(!inputs[i].automatic)u=inputs[i].input;
                    else if(history.empty())u=pilots[i].sample(world,m,i);
                    else {
                        u=pilots[i].samplePredicted(world,*seen,i,m.players[i]);
                        u.viewTick=seen->tick;
                    }
                    if(t&&!inputs[i].automatic)u.buttons&=~onceMask;
                }
                u.seq=m.tick+1;
            }
            const auto old=m;
            step(world,m,commands);
            if(automaticReach)for(auto& p:m.players)p.swipe=0;
            if(frozen) {
                block.push_back(commands);
                if(block.size()==tickRate) {
                    *frozen<<encodeRecording(world,m,block,false);
                    block.clear();
                }
            }
            if(old.round!=m.round)available=0;
            if(onTick)onTick(m);
            // A successful tag clears both focus meters on recall. Report
            // its cause once, before the return, never as a broken track.
            int tagged=-1;
            if(old.phase==Phase::Hunt && !world.land) {
                for(int i=0;i<2;++i)
                    if(!old.players[i].recalled&&m.players[i].recalled)tagged=i;
                if(m.outcome==Outcome::Focus||m.outcome==Outcome::Contact)tagged=1-m.winner;
                if(tagged>=0) {
                    const int attacker=1-tagged;
                    events.push_back({{"tick",m.tick},{"seat",attacker},{"action","tag"},{"target",tagged},
                        {"reason",m.players[attacker].role==Role::Cyborg?"focus":"contact"},
                        {"outcome",m.phase==Phase::Result?"win":"recall"}});
                }
            }
            for(int i=0;i<2;i++){
                if(!old.players[i].ready && m.players[i].ready)
                    events.push_back({{"tick",m.tick},{"seat",i},{"action","ready"}});
                if(!old.players[i].recalled&&m.players[i].recalled)
                    events.push_back({{"tick",m.tick},{"seat",i},{"action","recall"},{"feet",vec(m.players[i].feet)}});
                if(!old.players[i].vault && m.players[i].vault)
                    events.push_back({{"tick",m.tick},{"seat",i},{"action","vault"},{"landing",vec(m.players[i].vaultTo)}});
                if(world.land) {
                    const auto& p=m.players[i];const auto& k=p.pack;
                    if(k.serial!=old.players[i].pack.serial&&k.event!=FieldEvent::None)
                        events.push_back({{"tick",m.tick},{"seat",i},{"action","field"},{"message",eventName(k.event)},
                            {"health",k.health},{"goods",k.goods}});
                    if(!old.players[i].pack.hit&&k.hit) {
                        const int target=old.players[i].pack.target;
                        events.push_back({{"tick",m.tick},{"seat",i},{"action","hit"},
                            {"target",target},{"rival",target==int(herdSize)}});
                    }
                    if(!old.players[i].deployed&&p.deployed)
                        events.push_back({{"tick",m.tick},{"seat",i},{"action","shelter"},{"feet",vec(p.shelter)}});
                    if(!veiled(old.players[i])&&veiled(p))events.push_back({{"tick",m.tick},{"seat",i},{"action","pulse"}});
                    continue;
                }
                if(!old.players[i].swipe && m.players[i].swipe)
                    events.push_back({{"tick",m.tick},{"seat",i},{"action","swipe"}});
                if(!old.players[i].reachAge && m.players[i].reachAge && m.phase==Phase::Hunt)
                    events.push_back({{"tick",m.tick},{"seat",i},{"action","reach"},{"target",1-i}});
                if(old.players[i].reachAge && !m.players[i].reachAge && m.phase==Phase::Hunt && tagged<0)
                    events.push_back({{"tick",m.tick},{"seat",i},{"action","miss"},{"target",1-i},
                                      {"held_ticks",old.players[i].reachAge}});
                if(!sidestepping(old.players[i])&&sidestepping(m.players[i]))
                    events.push_back({{"tick",m.tick},{"seat",i},{"action","sidestep"}});
                if(!veiled(old.players[i])&&veiled(m.players[i]))
                    events.push_back({{"tick",m.tick},{"seat",i},{"action","pulse"}});
                if(old.players[i].focus==0 && m.players[i].focus>0)
                    events.push_back({{"tick",m.tick},{"seat",i},{"action","tracking"}});
                if(old.players[i].focus>0 && m.players[i].focus==0 && m.phase==Phase::Hunt && tagged<0) {
                    const auto& rival=m.players[1-i];
                    const auto& player=m.players[i];
                    auto eye=bodyOrigin(player);eye.y+=player.crouched?eyeLow:eyeStanding;
                    auto chest=bodyOrigin(rival);chest.y+=.68f*(rival.crouched?1.18f:1.8f);
                    const auto dx=player.feet.x-rival.feet.x,dz=player.feet.z-rival.feet.z;
                    const char* why=veiled(rival)?"pulse":!(commands[i].buttons&Focus)?"released":
                        std::hypot(dx,dz)>focusRange?"range":!lineOfSight(world,m,eye,chest)?"cover":"aim";
                    events.push_back({{"tick",m.tick},{"seat",i},{"action","escaped"},
                                      {"target",1-i},{"reason",why}});
                }
                if(!old.players[i].carrying && m.players[i].carrying)
                    events.push_back({{"tick",m.tick},{"seat",i},{"action",hasLure(m.players[i])?"lure_ready":"pickup"}});
                if(old.players[i].spare!=Spare::Seals && m.players[i].spare==Spare::Seals)
                    events.push_back({{"tick",m.tick},{"seat",i},{"action","fit_seals"}});
                if(old.players[i].seals && !m.players[i].seals && m.players[i].spare==Spare::Seals)
                    events.push_back({{"tick",m.tick},{"seat",i},{"action","seals_empty"}});
                if(old.players[i].spare!=Spare::Lure && m.players[i].spare==Spare::Lure)
                    events.push_back({{"tick",m.tick},{"seat",i},{"action","lure"},{"feet",vec(m.players[i].lureOrigin)}});
                if(old.control[i]==0 && m.control[i])
                    events.push_back({{"tick",m.tick},{"seat",i},{"action","control"}});
                if(!old.players[i].deployed&&m.players[i].deployed)events.push_back({{"tick",m.tick},{"seat",i},{"action","shelter"}});
            }
            if(beaconActive(m)&&!beaconActive(old))
                events.push_back({{"tick",m.tick},{"action","beacon"}});
            if(old.water<.75f && m.water>=.75f)
                events.push_back({{"tick",m.tick},{"action","high_tide"}});
            // Actions precede their consequences. Clients can stop on the final result event.
            if(old.phase!=m.phase) {
                Json event={{"tick",m.tick},{"phase",phase(m.phase)},{"round",m.round}};
                if(m.phase==Phase::Result) {
                    event["winner"]=int(m.winner);
                    event["hunt_ticks"]=m.huntElapsed;
                    event["score"]=m.score;
                    event["reason"]=outcomeName(m.outcome);
                    event["control_ticks"]=m.control;
                }
                events.push_back(event);
            }
        }
        if(!block.empty())*frozen<<encodeRecording(world,m,block,false);
        state=m;out["events"]=events;
        for(int seat=0;seat<2;++seat)if(inputs[seat].automatic)
            out["pilots"][seat]={{"policy",tactics[unsigned(pilots[seat].policy())]},
                                {"intent",pilots[seat].activity()}};
    } else if(op=="expect"){
        checkFields(j,{"op","id","path","equals","tolerance"});
        const auto snap=snapshot(world,state);
        auto path=j.at("path").get<std::string>();
        Json::json_pointer ptr(path);
        const auto& expected=j.at("equals");
        const bool exists=snap.contains(ptr);
        bool same=exists && snap.at(ptr)==expected;
        if(!same && world.land && path=="/digest" && expected.is_string())
            same=snapshot(world,state,Labels::BeforeRatchet).at("digest")==expected ||
                 snapshot(world,state,Labels::BeforeGloam).at("digest")==expected;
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
    } else if(op=="reset"){
        checkFields(j,{"op","id","seed","swapped","tick","tactics","levels","spares","delay_ticks","roster","bonds","full_prep"});
        const Roster roster{option(j,"roster",0,std::array{"kestrel","rook"},0)!=0,
                            option(j,"roster",1,std::array{"mantle","sail"},0)!=0};
        const auto delay=j.contains("delay_ticks")?j.at("delay_ticks"):Json(0);
        if(!delay.is_number_integer() || delay<0 || delay>24)
            throw std::invalid_argument("delay_ticks must be an integer in 0..24");
        if(!world.land&&(j.contains("bonds")||j.contains("full_prep")))
            throw std::invalid_argument("bonds and full_prep are island practice options");
        if(j.contains("full_prep")&&!j.at("full_prep").is_boolean())
            throw std::invalid_argument("full_prep must be a boolean");
        std::array<PracticePlan,2> plans;
        for(int seat=0;seat<2;++seat) {
            plans[seat].tactic=Tactic(option(j,"tactics",seat,tactics,0));
            plans[seat].difficulty=Difficulty(option(j,"levels",seat,levels,1));
            plans[seat].spare=SparePlan(option(j,"spares",seat,spares,0));
            plans[seat].bond=BondPlan(option(j,"bonds",seat,bonds,0));
            if(j.value("full_prep",false))plans[seat].readiness=Readiness::FullTime;
        }
        const auto origin=j.contains("tick")?j.at("tick"):Json(0);
        if(!origin.is_number_integer() || origin<0 || origin>4294967295ull)
            throw std::invalid_argument("tick must be an unsigned 32-bit integer");
        const bool swap=j.value("swapped",false);
        const auto value=j.contains("seed")?j.at("seed"):Json(1);
        if(!value.is_number_integer() || value<0 || value>4294967295ull)
            throw std::invalid_argument("seed must be an unsigned 32-bit integer");
        reset(value.get<std::uint32_t>());
        state.roster=roster;
        if(delay!=0)history.resize(2+delay.get<std::size_t>());
        state.tick=origin.get<std::uint32_t>();
        for(int seat=0;seat<2;++seat)pilots[seat].reset(seed,plans[seat]);
        if(swap)std::swap(state.players[0].role,state.players[1].role);
        // Replay starts from the same seats and clock, independent of policy,
        // reaction delay, or the seed that originally generated the inputs.
        if(frozen)*frozen<<startCommand(state.tick,swap,state.roster).dump()<<'\n';
    } else if(op=="survey") {
        out["survey"]=survey(world,state,j);
    } else {
        checkFields(j,{"op","id"});
        if(op=="describe")out["capabilities"]=info(world);
        else if(op=="map")out["map"]=level(world);
        else if(op!="observe")throw std::invalid_argument("Unknown op. Send {\"op\":\"describe\"}.");
    }
    out["seed"]=seed;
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
