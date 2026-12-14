#pragma once
#include "undertow/content.hpp"
#include <glm/glm.hpp>

namespace undertow {
// Static geometry spans the whole fjord. Each pass gets its own clipped
// list, since a shadow caster can be outside the player's camera.
struct Batch {
    glm::vec3 center{},extent{};
    Draw indices{};
};
struct Frustum {
    std::array<glm::vec4,6> planes{};
    explicit Frustum(const glm::mat4& viewProjection);
    bool sees(glm::vec3 center,glm::vec3 extent) const;
};
struct Visibility {
    std::vector<Batch> chunks;
    std::array<Draw,2> firstPerson{},silhouette{},midDetail{};
    // Reorder the station index range only. Vertices and the other asset
    // offsets retain their cooked layout. Append first-person subsets.
    std::vector<std::uint32_t> partition(const Scene&);
    void collect(std::vector<std::uint32_t>&,const Frustum&,glm::vec3 eye,float minimumY) const;
};
} // namespace undertow
