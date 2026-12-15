#pragma once
#include <array>
#include <cstdint>

namespace undertow::surfaces {
inline constexpr std::array names{
    "concrete_wall_009",
    "dirty_concrete",
    "seaside_rock",
    "metal_plate_02",
    "rusty_metal_02",
    "terlenka",
    "fabric_leather_02",
    "pine_bark",
    "concrete_layers",
    "pine_tree_01_twig",
    "kestrel",
    "mossy_rock",
    "coast_rocks_01",
    "coast_rocks_05",
    "fern_02",
    "shrub_03",
    "forest_ground_04",
    "forest_leaves_02",
    "mud_forest"
};
inline constexpr std::uint32_t side=1024, layers=std::uint32_t(names.size());
inline constexpr std::uint32_t panoramaW=2048, panoramaH=1024;
inline constexpr std::array<std::uint32_t,5> header{0x34465355,side,layers,panoramaW,panoramaH};
inline constexpr std::size_t planeBytes=side*side*layers*4;
inline constexpr std::size_t skyBytes=panoramaW*panoramaH*8;
inline constexpr std::uint32_t skyFieldW=480, skyFieldH=720;
inline constexpr std::size_t skyFieldBytes=skyFieldW*skyFieldH*4;
} // namespace undertow::surfaces
