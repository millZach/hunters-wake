#pragma once
#include "undertow/match.hpp"
#include <glm/glm.hpp>
#include <cmath>
#include <memory>
#include <string>

namespace undertow {
struct FootIntent {
    glm::vec3 sole{};
    float pitch{},roll{},phase{};
};
struct Gait {
    std::array<FootIntent,2> feet{};
    struct Treads {float from{-1},to{-1},progress{},redirect{};};
    std::array<Treads,2> treads{};
    float tuck{},low{};
    // Body-relative movement used by the torso and the arms. The feet
    // still use the exact ground speed so a planted sole stays put.
    struct Drive {
        float run{},moving{},lateral{},lead{},rest{},jump{};
        void easeFrom(const Drive& from,float t) {
            for(auto field:{&Drive::run,&Drive::moving,&Drive::lateral,&Drive::lead,&Drive::rest,&Drive::jump})
                this->*field=std::lerp(from.*field,this->*field,t);
        }
    } drive;
    bool active{},ready{},onSoil{};
    float guard{},reaction{},armRoom{1};
    int lead{}; // foot carrying a close reach, or zero during ordinary travel
    float load{};
};
// A frozen posture only needs the animation inputs. Keeping this separate
// from the camera, UI and effects also avoids retaining previous recalls.
struct PoseFrame {
    std::array<Gait,2> gait{};
    Match match{};
    int seat{};
    float yaw{},seconds{},stride{};
    float localStride{},localLow{},remoteLow{},localAim{},remoteAim{},landing{};
    struct Handling {
        float collect{},place{},drop{}; // independent fractions remaining
        glm::vec3 source{};
        float swipeFor{};
        float protectedFor{},veilFor{}; // seconds of protection and pulse cooldown remaining
    };
    std::array<Handling,2> hands{};
    glm::vec3 contactTarget{}; // last reachable shoulder in Mantle's local frame
    float contactReach{},contactSide{1},finishAge{2};
    float focusLight{},tracing{};
    float glance{}; // Head turn relative to the shoulders in a posed study.
    bool observer{};
};
struct View : PoseFrame {
    glm::vec3 eye{};
    float pitch{},feedback{},remoteSpeed{};
    float hunt{},frameMs{},avgHz{},correction{};
    // Presentation follows confirmed changes even when the displayed remote
    // pose is interpolated. These never feed back into simulation state.
    struct Recall {
        float age{1.f},yaw{};
        glm::vec3 origin{};
        std::shared_ptr<const PoseFrame> posture;
    };
    std::array<Recall,2> recall{};
    static constexpr float liftStart=.205f,liftEnd=.614f,lidClosed=.857f,liftCycle=1.21f;
    std::array<float,supplyCount> returning{}; // seconds left on each case lift
    std::array<std::uint8_t,2> observed{};
    float focusDistance{},fNumber{8.f},magnification{};
    float lensAngle() const {
        return fov*(1.f-magnification*(match.roster.rook?.735f:.659f));
    }
    bool contactLatched{};
    bool body{},temporal{true},still{},cameraCut{};
    float volume{.92f}, sensitivity{1.f}, fov{71.f}, hudScale{1.f};
    bool contrast{}, invert{}, options{}, pad{}, binding{}, settingsFailed{}, captions{};
    struct Cue {
        const char* sound{};
        const char* direction{};
        std::uint32_t until{};
        int priority{};
        enum class Hint { None, Pulse, Tracking } hint{};
    } cue;
    int option{}, rebind{},recipe{};
    bool kit{};
    std::string keys[10]{"W","S","A","D","Left Shift","Left Ctrl","Space","E","Q","H"};
    std::string status{};
    bool hud{}, help{}, debug{}, captured{}, connected{}, placeable{}, nearby{}, canFit{}, failed{};
    bool practice{},paused{};
    bool showRemote{true};
    std::array<glm::vec4,herdSize-outerDens> coats{}; // observed pigment, indexed by central den
    bool shorebearStudy{}; // Retain the original library poses in the model inspector.
};
inline glm::vec3 xyz(Vec3 v) { return {v.x,v.y,v.z}; }
} // namespace undertow
