#pragma once
#include "undertow/match.hpp"
#include <glm/glm.hpp>
#include <string>

namespace undertow {
struct View {
    Match match{};
    int seat{};
    glm::vec3 eye{};
    float yaw{}, pitch{}, seconds{}, stride{}, feedback{}, remoteSpeed{};
    float hunt{}, frameMs{}, avgHz{}, correction{};
    float localStride{}, localLow{}, remoteLow{}, localAim{}, remoteAim{}, landing{};
    std::array<float,2> reach{};  // signed progress remaining, collect (+) or deploy (-)
    // Presentation follows confirmed changes even when the displayed remote
    // pose is interpolated. These never feed back into simulation state.
    struct Recall { float age{1.f},yaw{}; glm::vec3 origin{}; };
    std::array<Recall,2> recall{};
    std::array<glm::vec3,2> handTarget{};
    std::array<std::uint8_t,2> observed{};
    glm::vec3 contactTarget{};
    float contactReach{},contactSide{1},finishAge{2},focusLight{};
    bool contactLatched{};
    bool body{}, observer{}, temporal{true}, still{}, cameraCut{};
    float volume{.92f}, sensitivity{1.f}, fov{71.f}, hudScale{1.f};
    bool contrast{}, invert{}, options{}, pad{}, binding{}, settingsFailed{};
    int option{}, rebind{};
    std::string keys[10]{"W","S","A","D","Left Shift","Left Ctrl","Space","E","Q","H"};
    std::string status{};
    bool hud{}, help{}, debug{}, captured{}, connected{}, placeable{}, nearby{}, failed{};
    bool showRemote{true};
};
inline glm::vec3 xyz(Vec3 v) { return {v.x,v.y,v.z}; }
} // namespace undertow
