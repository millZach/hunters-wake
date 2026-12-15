#pragma once

#include "undertow/world.hpp"
#include "undertow/field_state.hpp"

namespace undertow {
inline constexpr int tickRate = 60, snapshotRate = 30;
inline constexpr float dt = 1.f / tickRate;
inline constexpr float eyeStanding = 1.63f, eyeLow = 1.01f;
inline constexpr int prepTicks = 24*tickRate, huntTicks = 120*tickRate;
inline constexpr int floodTicks=23*tickRate, beaconTicks=75*tickRate;
inline constexpr int beaconGoal=7*tickRate;
inline constexpr float beaconRadius=2.08f;
inline constexpr int lureTicks=8*tickRate, lureDelay=48, sealTicks=8*tickRate;
inline constexpr int islandPrep=5*60*tickRate,islandHunt=15*60*tickRate;
inline int prepareTime(const World& w){return w.land?islandPrep:prepTicks;}
inline int huntTime(const World& w){return w.land?islandHunt:huntTicks;}
enum class Outcome : std::uint8_t { Pending, Contact, Focus, Beacon, Recall, Draw, Wildlife };
// A mantle pulse trades contact for a short, conspicuous break in tracking.
inline constexpr int veilDuration = 84, veilRecovery = 20, veilCycle = 480;
inline constexpr int reachTicks=13, swipeTicks=21;
inline constexpr float reachStart=1.83f, contactRange=1.05f;
inline constexpr int focusDuration = 69, focusGrace = 4;
inline constexpr float focusRange = 25.f;
inline constexpr unsigned maxViewAge=14; // upper bound for the impaired local link
inline constexpr int escapeWindow = 4*tickRate;
inline constexpr int vaultTicks=40, sidestepTicks=18, sidestepCycle=5*tickRate;
enum class Role : std::uint8_t { Cyborg, Alien };
// The match owns one hunter per side. Rematches exchange seats, not loadouts.
struct Roster {
    bool rook{}, sail{};
    bool original(Role side) const {return side==Role::Cyborg?rook:sail;}
    const char* name(Role side) const {
        return side==Role::Cyborg?(rook?"Rook":"Kestrel"):(sail?"Sail":"Mantle");
    }
    const char* id(Role side) const {
        return side==Role::Cyborg?(rook?"rook":"kestrel"):(sail?"sail":"mantle");
    }
};
enum class Phase : std::uint8_t { Waiting, Prepare, Hunt, Result };
enum Action : std::uint16_t {
    Sprint = 1, Crouch = 2, Interact = 4, Shelter = 8, Focus = 16, Jump = 32, Ready = 64, Strike = 128,
    Mend = 256, Bind = 512, Ward = 1024, Decoy = 2048, Evolve = 4096, Scope = 8192, Shroud = 16384
};
inline constexpr std::uint16_t craftMask=Shelter|Mend|Bind|Ward|Decoy|Evolve|Shroud;
inline constexpr std::uint16_t onceMask=Interact|Jump|Ready|craftMask;
inline constexpr std::uint16_t actionMask=onceMask|Sprint|Crouch|Focus|Strike|Scope;
struct Input {
    std::uint32_t seq{};
    float forward{}, strafe{}, yaw{}, pitch{};
    std::uint16_t buttons{};
    std::uint32_t viewTick{}; // displayed rival pose, zero for the current tick
};
// The second cell can be spent exactly once, even after the effect ends.
enum class Spare : std::uint8_t { Unspent, Lure, Seals };
struct Hunter {
    Vec3 feet{}, velocity{}, shelter{}, vaultFrom{}, vaultTo{}, lureOrigin{};
    float yaw{}, pitch{}, focus{}; // focus is normalized progress towards a tag
    std::uint32_t ack{};
    std::uint16_t pulse{}; // ticks until the alien can initiate another pulse
    std::uint8_t grace{}, jumpWindow{}, groundWindow{}, escape{}, vault{}, reachAge{}, swipe{};
    std::uint16_t burst{},lure{},seals{};
    Spare spare{};
    Pack pack{};
    bool sideHeld{},strikeHeld{};
    Role role{};
    bool active{}, grounded{}, crouched{}, carrying{}, deployed{}, splashing{}, ready{}, recalled{}, aiming{};
};
inline bool hasLure(const Hunter& p) {return p.carrying && p.spare==Spare::Unspent && (p.deployed||p.recalled);}
inline int lureBeat(const Hunter& p) {
    // A short delay lets the owner leave the source before the first step.
    // The broken rhythm and brief rest match a stop-and-go approach.
    if(!p.lure || p.lure>lureTicks-lureDelay)return -1;
    const int age=lureTicks-lureDelay-p.lure;
    const int part=age%148;
    return part>=107?-1:(age/148)*6+part/18;
}
inline bool sidestepping(const Hunter& p) { return p.burst > sidestepCycle-sidestepTicks; }
inline bool veiled(const Hunter& p) { return p.pulse > veilCycle-veilDuration; }
inline bool recovering(const Hunter& p) { return p.pulse > veilCycle-veilDuration-veilRecovery; }
struct Match {
    std::uint32_t tick{}, round{1}, remaining{}, huntElapsed{};
    Phase phase{Phase::Waiting};
    std::int8_t winner{-1};
    float water{-0.25f};
    std::array<std::int8_t,supplyCount> pickupOwner{-1,-1,-1,-1,-1};
    std::array<std::uint16_t,2> control{};
    Outcome outcome{Outcome::Pending};
    std::array<Hunter, 2> players{};
    std::array<std::uint16_t, 2> score{};
    // Authoritative target history. Never accept target positions from peers.
    struct Sight {Vec3 base; std::uint32_t tick; bool low, visible;};
    std::array<Sight,maxViewAge> trail{},cyborgTrail{};
    std::uint8_t sightAge{};
    Roster roster{};
    bool wild{};
    Wilderness field{};
};
// A tap starts a committed reach. Keep dating the displayed pose
// throughout that movement, including the frames after the release.
inline bool needsView(const Match& m,const Hunter& p,const Input& in) {
    if(p.role==Role::Cyborg)return (in.buttons&Focus)!=0;
    return m.wild&&((in.buttons&Strike)||(p.reachAge&&p.reachAge<reachTicks));
}
// One source for the cue in the sound mix, captions, optional senses
// and practice opponent. Wildlife focus never warns a hidden rival.
inline float focusWarning(const Match& m,const Hunter& source) {
    if(!m.wild)return source.focus;
    if(source.pack.target!=int(herdSize))return 0;
    if(source.crouched&&source.pack.hushed()&&source.focus<.5f)return 0;
    return source.focus;
}
// Quiet the steps that would have made noise. Dry travel, standing still,
// crouching and the louder pulse leave the rest of the charge intact.
inline bool quietWading(const Match& m,const Hunter& p) {
    return p.seals && p.grounded && !p.crouched && !veiled(p) && p.feet.y<m.water &&
           p.velocity.x*p.velocity.x+p.velocity.z*p.velocity.z>1.f;
}
inline bool beaconActive(const Match& m) {return m.phase==Phase::Hunt&&m.remaining<=beaconTicks;}
bool onBeacon(const World&,const Hunter&);
const char* outcomeName(Outcome);
// Fixed ticks. These functions do no networking, disk access or presentation.
Match newMatch(const World&);
void step(const World&, Match&, const std::array<Input, 2>&);
void predict(const World&, const Match&, int seat, Hunter& player, const Input&);
// Advance only an observed rival's occupancy, without guessing their inputs.
// The caller supplies the same pre-step poses used by the local motor.
void forecastRival(const World&,const Match&,int seat,Hunter&,float retention);
// The collision capsule must clear the ledge before crossing. Pose and sight
// use the same continuous body path as the hunter tucks their feet under them.
Vec3 bodyOrigin(const Hunter&);
bool vaultTarget(const World&,const Match&,int seat,const Hunter&,Vec3& destination);
// Step the front-facing reach after both bodies have moved. The caller
// decides whether this is a server tag or a local occupancy forecast.
bool advanceReach(const World&,const Match&,Hunter& alien,const Hunter& cyborg,bool strike);
// Effective leaf area along a view, zero on Tide Station. Saturates in thick cover.
float leafDepth(const World&,Vec3 from,Vec3 to);
bool lineOfSight(const World&, const Match&, Vec3 from, Vec3 to);
// Height of the nearest walkable surface for foot placement on ramps and slabs.
float supportOffset(const World&,const Match&,Vec3 floorPoint);
// Nearest available supply within reach, or -1. Identical for play, HUD and agents.
int nearbyPickup(const World&, const Match&, int seat);
bool canPlace(const World&, const Match&, int seat, Vec3& position);
bool canFitSeals(const World&,const Match&,int seat);
enum class Tactic : std::uint8_t { Auto, Stalk, Rush, Flank, Ambush };
enum class Difficulty : std::uint8_t { Relaxed, Standard, Veteran };
// A preference drives the same collection and fitting actions used in play.
// It never grants an item or extends preparation.
enum class SparePlan : std::uint8_t { Auto, None, Lure, Seals };
enum class BondPlan : std::uint8_t { Auto, None, Evolve, Shroud };
enum class Readiness : std::uint8_t { Offer, FollowPlayer, FullTime };
struct PracticePlan {
    Tactic tactic{Tactic::Auto};
    Difficulty difficulty{Difficulty::Standard};
    SparePlan spare{SparePlan::Auto};
    BondPlan bond{BondPlan::Auto};
    Readiness readiness{Readiness::Offer};
};
// Each player owns its own memory. No process-wide mutable navigation or RNG.
struct PracticePilot {
    std::uint32_t seed{1};
    Input sample(const World&, const Match&, int seat);
    // As on a real client, movement is predicted locally. Inventory, phases,
    // rival motion and combat feedback still come from the received snapshot.
    Input samplePredicted(const World&,const Match& received,int seat,const Hunter& local);
    void reset(std::uint32_t variation=1,PracticePlan plan={});
    Tactic policy() const {return tactic;}
    const char* activity() const {return intent;}
private:
    PracticePlan plan{};
    Vec3 buildSite{},startSite{};
    bool hasStart{};
    std::uint32_t buildUntil{},buildAttempt{};
    Tactic tactic{};
    std::uint32_t round{}, key{}, last{}, perceived{}, stimulus{}, nextPlan{}, nextScan{}, began{}, nextDecision{};
    std::uint32_t concealUntil{},coverCheck{},warningSince{},regroupUntil{},listenUntil{},lureUntil{};
    std::uint32_t notice{},switchAt{};
    int watchSide{},breach{},lastPickup{-1};
    Vec3 memory{}, waypoint{}, goal{}, lastProgress{}, lastSample{},refuge{},searchPoint{};
    std::vector<Vec3> path,walkable;
    std::uint64_t walkMap{};
    std::size_t next{};
    unsigned leg{}, routeId{}, seenTicks{}, recognition{}, failures{},turnTicks{1};
    float faceLedge{},dodgeSide{};
    // One short recovery run. Only the visible approach sets its endpoint.
    Vec3 cutTo{};
    std::uint32_t cutUntil{},nextCut{};
    unsigned retreatTicks{};
    bool saw{}, heard{}, crossing{},returned{},lostRival{},approachingLedge{},hasSearch{},lureHandled{};
    const char* intent{"waiting"};
    Input previous{};
    Input range(const World&,const Match&,int);
    void steer(const World&,const Match&,int,Input&,Vec3,bool sprint=true);
};
} // namespace undertow
