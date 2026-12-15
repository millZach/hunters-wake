#pragma once
#include <cstddef>

namespace undertow::foliage {
// A byte measures the projected area of leaves per cell face. The server
// loads thirteen small fields, independent of the number of plants.
struct Grid {
    int edge,levels;
    float pitch;
    constexpr int size() const {return edge*edge*levels;}
    constexpr int index(int x,int y,int z) const {return (y*edge+z)*edge+x;}
};
inline constexpr Grid crown{32,64,.4f},shrub{20,14,.13f};
inline constexpr int bytes=9*crown.size()+4*shrub.size();
constexpr int start(int i){return i<9?i*crown.size():9*crown.size()+(i-9)*shrub.size();}
inline constexpr float units=32.f;

// Share the main camera's variation, crown spread and LOD bands. Shadow
// and reflection passes have independent ranges and never affect play.
constexpr float variation(unsigned id){return float((id*2654435761u)>>24u)*(1.f/255.f);}
constexpr float band(float distance,float scatter){return distance*(.94f+.12f*scatter);}
constexpr int level(float range,float close=23.f){return range<close?0:range<76.f?1:2;}
constexpr float spread(unsigned id,int tier) {
    return (.731f+.579f*float(((id*308782289u)>>16u)&255u)/255.f)*(tier==2?1.156f:tier==1?1.07f:1.f);
}
inline constexpr float brushEnd=52.f,fernEnd=43.f;
}
