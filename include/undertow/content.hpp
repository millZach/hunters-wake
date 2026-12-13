#pragma once
#include "undertow/world.hpp"
#include <span>
#include <string>

namespace undertow {
// The scene file is client-only. The world file is all the server has to load.
struct Vertex {
    Vec3 position, normal;
    std::uint32_t color, material;
};
static_assert(sizeof(Vertex) == 32);
enum Asset : std::uint32_t { Station, CyborgBody, AlienBody, Supply, Cover, Barrier, AssetCount };
struct Draw { std::uint32_t first{}, count{}; };
struct Scene {
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
    std::array<Draw, AssetCount> draws{};
};
std::uint64_t writeContent(const std::filesystem::path& path, const World&, const Scene&);
Scene readScene(const std::filesystem::path& path, std::uint64_t fingerprint);
} // namespace undertow
