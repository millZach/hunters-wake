#pragma once
#include "undertow/content.hpp"
#include <glm/glm.hpp>

namespace undertow {
// Static geometry spans the whole fjord. Each pass gets its own clipped
// list, since a shadow caster can be outside the player's camera.
struct Batch {
    glm::vec3 center{},extent{};
    Draw indices{};
    std::uint32_t firstCaster{},pastCaster{};
};
// A continuous range of screen rows in the tide reflection, including
// the displacement of the two water samples and the wet apron.
struct TideRows {
    float top=0,bottom=1;
};
TideRows tideRows(const glm::mat4& inverse,glm::vec3 eye,const World&,float water);
struct Frustum {
    std::array<glm::vec4,6> planes{};
    explicit Frustum(const glm::mat4& viewProjection,TideRows rows={});
    bool sees(glm::vec3 center,glm::vec3 extent) const;
};
// First-person geometry is clustered in its original triangle order, so
// skipping hidden clusters leaves the depth and material ordering unchanged.
struct BodyRanges {
    struct Bound { glm::vec3 center,extent; unsigned joint; };
    struct Range { Draw draw; std::uint32_t first,end; };
    std::vector<Bound> bounds;
    std::vector<Range> ranges;
    void partition(const Scene&,std::span<const std::uint32_t>,Draw);
    void collect(std::vector<Draw>& out,const glm::mat4& clip,
                 std::span<const glm::mat4,jointCount> pose) const;
};
struct Visibility {
    std::vector<Batch> chunks;
    Draw occluders{},steelCover{};
    struct Caster {
        Draw draw;
        bool moves;
        glm::vec3 center{},extent{};
        Draw distant{};
    };
    std::vector<Caster> casters;
    // The wide projection and static scene are fixed for the map lifetime.
    // Only foliage bends. Preserve triangle order within each draw class.
    void collectSun(std::vector<Draw>&,const Frustum&,bool moving) const;
    // Reject only complete runs of triangles, then rejoin neighbouring
    // survivors. Keep the cell and material ordering of the colour pass.
    struct Surfaces { std::vector<Draw> solid,leaves; };
    void surfaces(Surfaces&,std::span<const std::uint32_t> visible,
                  const Frustum&,float minimumY,bool distant=false) const;
    static constexpr float districtCell=.078f, propCell=.031f;
    std::array<Draw,AssetCount> distantProps{};
    static constexpr float mediumCell=.007f, nearCell=.0031f;
    std::array<Draw,hunterBodies.size()> silhouette{},midDetail{},nearDetail{};
    std::array<BodyRanges,hunterBodies.size()> firstPerson;
    // Reorder the station index range only. Vertices and the other asset
    // offsets retain their cooked layout. Append first-person subsets.
    std::vector<std::uint32_t> partition(const Scene&);
    void collect(std::vector<std::uint32_t>&,const Frustum&,glm::vec3 eye,float minimumY) const;
};
} // namespace undertow
