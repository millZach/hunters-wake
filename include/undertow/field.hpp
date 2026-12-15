#pragma once
#include "undertow/match.hpp"
#include "undertow/island.hpp"

namespace undertow {
struct Recipe {
    Action action;
    const char* id;
    const char* title;
    std::array<std::uint8_t,3> cost;
    bool atCamp{};
};
inline constexpr std::array<Recipe,7> recipes{{
    {Shelter,"shelter","Recall shelter",{2,1,0}},
    {Ward,"ward","Barricade",{2,0,0}},
    {Bind,"bind","Tide snare",{1,1,0}},
    {Mend,"mend","Field dressing",{0,2,0}},
    {Decoy,"decoy","Echo lure",{0,1,0}},
    {Evolve,"evolve","Tideglass bond",{0,2,2},true},
    {Shroud,"shroud","Stealth bond",{0,2,2},true}
}};
inline constexpr int noCache=-1;
inline constexpr unsigned bearOffset=cacheCount+supplyCount;
inline constexpr float gatherRange=2.45f;
inline constexpr std::uint8_t shadeLimit=100;
// All queries use the same authoritative inventory and placement rules
// as step(). No recipe or item selection arrives from a world coordinate.
int fieldPickup(const World&,const Match&,int);
CacheSite resource(const World&,const Match&,unsigned id);
bool atCamp(const World&,const Match&,int);
bool fieldBuildSite(const World&,const Match&,int,Vec3&,bool ring=false);
FieldEvent craftCheck(const World&,const Match&,int,const Recipe&,Vec3& position);
const char* eventName(FieldEvent);
const char* craftLabel(const Recipe&,Role);
float rainfall(const Match&);
float sightRange(const Match&,const Hunter&);
float clawReach(const Match&,const Hunter&);
float concealment(const Hunter&);
bool canStrikeRival(const World&,const Match&,int,bool completes);

// Read-only island queries. The same clearance checks and bounded search
// drive the practice pilot. The two levels of the station are in map().
bool islandFooting(const World&,const Match&,int seat,Vec3& point);
struct Trail {
    std::vector<Vec3> points;
    bool restricted{};
};
Trail islandTrail(const World&,const Match&,int seat,Vec3 destination);

namespace sim {
void report(Hunter&,FieldEvent);
void salvage(const World&,Match&,int,std::uint16_t);
void wildlife(const World&,Match&,const std::array<Input,2>&);
// Post-movement constraint only. The server alone emits either event.
bool catchInRing(Phase,Works&,Hunter&);
void finishWild(Match&,int victim,bool animal);
void conceal(const World&,const Match&,Hunter&,const Input&);
}
} // namespace undertow
