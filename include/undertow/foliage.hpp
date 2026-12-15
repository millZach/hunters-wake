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

// A tree keeps the same silhouette at every distance. Only the trunk
// mesh changes in steps. The two extra spray widths also weight their
// projected area when the simulation samples the crown.
constexpr float variation(unsigned id){return float((id*2654435761u)>>24u)*(1.f/255.f);}
constexpr float band(float distance,float scatter){return distance*(.94f+.12f*scatter);}
constexpr int trunk(float range,float close=23.f){return range<close?0:range<76.f?1:2;}
constexpr float spread(unsigned id) {
    return .731f+.579f*float(((id*308782289u)>>16u)&255u)/255.f;
}
struct Sprays {float fine,side;};
constexpr Sprays sprays(float range) {
    auto width=[range](float nearRange,float farRange) {
        if(range<=nearRange)return 1.f;
        if(range>=farRange)return 0.f;
        const float t=(farRange-range)/(farRange-nearRange);
        return t*t*(3.f-2.f*t);
    };
    return {width(13.f,34.f),width(38.f,92.f)};
}
inline constexpr float brushEnd=52.f,fernEnd=43.f;
}
