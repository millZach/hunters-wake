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
    std::string status{};
    bool hud{}, help{}, debug{}, captured{}, connected{}, placeable{}, nearby{}, failed{};
    bool showRemote{true};
};
inline glm::vec3 xyz(Vec3 v) { return {v.x,v.y,v.z}; }
} // namespace undertow
