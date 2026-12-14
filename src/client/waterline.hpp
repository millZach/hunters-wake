#pragma once
#include "undertow/content.hpp"
#include <algorithm>
#include <cmath>
#include <glm/vec2.hpp>

namespace undertow {
// Approximate shortest distance to a solid crossing the tide. Each channel
// represents a different height. This includes thin railings and irregular
// rocks that are absent from the collision hull. No per-frame rebuild.
struct Waterline {
    using Sample=std::array<std::uint8_t,4>;
    static constexpr int side=1024;
    static constexpr float scale=16.f;
    static constexpr float levels[]{-.244f,.067f,.397f,.743f};
    std::vector<Sample> pixels;

    explicit Waterline(const Scene& scene):pixels(side*side,Sample{255,255,255,255}) {
        const Draw station=scene.draws[Station];
        auto point=[&](unsigned i){return scene.vertices[scene.indices[i]].position;};
        for(auto i=station.first;i<station.first+station.count;i+=3) {
            auto a=point(i),b=point(i+1),c=point(i+2);
            if(std::min({a.y,b.y,c.y})>levels[3]||std::max({a.y,b.y,c.y})<=levels[0])continue;
            // Sorting the vertices makes one crossing always lie on AC.
            if(b.y<a.y)std::swap(a,b);
            if(c.y<b.y)std::swap(b,c);
            if(b.y<a.y)std::swap(a,b);
            for(int k=0;k<4;++k) {
                const float y=levels[k];
                if(a.y>y||c.y<=y)continue;
                auto cut=[&](Vec3 lo,Vec3 hi) {
                    const float t=(y-lo.y)/(hi.y-lo.y);
                    return glm::vec2(std::lerp(lo.x,hi.x,t),std::lerp(lo.z,hi.z,t))*scale+float(side/2);
                };
                trace(cut(a,c),y<b.y?cut(a,b):cut(b,c),k);
            }
        }
        // Symmetric chamfer distance in tenths of a texel. A pair of
        // sweeps propagates all four planes without a queue or a blur.
        sweep(1);sweep(-1);
    }
private:
    void trace(glm::vec2 a,glm::vec2 b,int k) {
        const auto d=b-a;
        float low=0,high=1;
        for(int axis=0;axis<2;++axis) {
            if(std::abs(d[axis])<1e-6f) {
                if(a[axis]<0||a[axis]>=side)return;
                continue;
            }
            const float l=-a[axis]/d[axis],h=(side-a[axis])/d[axis];
            low=std::max(low,std::min(l,h));high=std::min(high,std::max(l,h));
        }
        if(low>high)return;
        const float n=std::max(std::abs(d.x),std::abs(d.y))*(high-low);
        const int steps=std::max(1,int(std::ceil(n*1.5f)));
        for(int i=0;i<=steps;++i) {
            const auto p=a+d*std::lerp(low,high,float(i)/steps);
            auto at=[](float x){return std::clamp(int(x),0,side-1);};
            pixels[at(p.y)*side+at(p.x)][k]=0;
        }
    }
    void sweep(int dir) {
        for(int i=0;i<side*side;++i) {
            const int n=dir>0?i:side*side-1-i;
            if(i%side==0||i%side==side-1||i<side)continue;
            const int back=n-dir*side;
            for(int k=0;k<4;++k) {
                auto& s=pixels[n][k];
                const int edge=std::min(pixels[back][k],pixels[n-dir][k])+10;
                const int corner=std::min(pixels[back-1][k],pixels[back+1][k])+14;
                s=static_cast<std::uint8_t>(std::min({int(s),edge,corner}));
            }
        }
    }
};
} // namespace undertow
