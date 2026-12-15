#pragma once
#include "undertow/content.hpp"
#include "undertow/island.hpp"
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
    struct Breaker {
        glm::vec2 center,inward;
        float steepness;
    };
    std::vector<Breaker> breakers;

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
    // Append the island as a second tile. R stores the height relative
    // to mean sea level, G and B the distances to open sea and dry shore.
    // A is a neighbourhood average for the direction of shoaling waves.
    // The 600 by 800 metre survey gives a 3:4:5 texel in units of 25/128 m.
    template<class Height>
    void addIsland(Height height,std::span<const Plant> plants={}) {
        constexpr int count=side*side;
        pixels.resize(2*count);
        Sample* tile=pixels.data()+count;
        for(int j=0;j<side;++j)for(int i=0;i<side;++i) {
            const float x=((i+.5f)/side-.5f)*600.f,z=((j+.5f)/side-.5f)*800.f;
            const float y=height(x,z);
            auto& sample=tile[j*side+i];
            sample[0]=std::uint8_t(std::clamp((y+5)*31.875f+.5f,0.f,255.f));
            sample[1]=y< -1.2f?0:255;
            sample[2]=y>.32f?0:255;
        }
        // Rocks can break a wave before it reaches the dry beach. Stamp
        // a rounded footprint for the same placed stones as the client.
        for(const auto& rock:plants) {
            if(rock.kind!=Growth::Boulder||rock.base.y>1.74f)continue;
            const float r=rock.scale*.945f;
            const float x=(rock.base.x/600.f+.5f)*side-.5f;
            const float z=(rock.base.z/800.f+.5f)*side-.5f;
            const int span=int(r*(side/600.f))+1;
            for(int j=std::max(0,int(z)-span);j<=std::min(side-1,int(z)+span);++j)
            for(int i=std::max(0,int(x)-span);i<=std::min(side-1,int(x)+span);++i) {
                const float dx=(i-x)*(600.f/side),dz=(j-z)*(800.f/side);
                const float rr=r*r-dx*dx-dz*dz;
                if(rr<=0)continue;
                const float top=rock.base.y+std::sqrt(rr);
                auto& pixel=tile[j*side+i];
                pixel[0]=std::max(pixel[0],std::uint8_t(std::clamp((top+5)*31.875f+.5f,0.f,255.f)));
                if(top>.32f)pixel[2]=0;
            }
        }
        for(int dir:{1,-1})for(int k=0;k<count;++k) {
            int at=dir>0?k:count-1-k;
            auto extend=[&](int from,int cost) {
                for(int c:{1,2})tile[at][c]=std::uint8_t(std::min<int>(tile[at][c],tile[from][c]+cost));
            };
            const int col=k%side;
            if(col)extend(at-dir,3);
            if(k<side)continue;
            const int prior=at-dir*side;
            extend(prior,4);
            if(col)extend(prior-dir,5);
            if(col+1<side)extend(prior+dir,5);
        }
        for(int j=0;j<side;++j)for(int i=0;i<side;++i) {
            int sum=0;
            for(int y=-2;y<=2;++y) {
                const auto row=tile+std::clamp(j+y,0,side-1)*side;
                for(int x=-3;x<=3;++x)sum+=(3-std::abs(y))*(4-std::abs(x))*row[std::clamp(i+x,0,side-1)][0];
            }
            tile[j*side+i][3]=std::uint8_t((sum+72)/144);
        }
        // One patch of spray per few metres of exposed waterline. Use
        // the averaged gradient, so a single pebble cannot turn a breaker.
        // The shader tests the actual tide and crest at time of release.
        breakers.clear();
        for(int y=4;y<side-4;y+=4)for(int x=4;x<side-4;x+=4) {
            int best=0,error=15;
            for(int j=y;j<y+4;++j)for(int i=x;i<x+4;++i) {
                const int k=j*side+i;
                const auto sample=tile[k];
                if(sample[1]>84||sample[2]>9)continue;
                const int delta=std::abs(int(sample[0])-153);
                if(delta<error) {best=k;error=delta;}
            }
            if(!best)continue;
            const glm::vec2 center{((best%side+.5f)/side-.5f)*600.f,((best/side+.5f)/side-.5f)*800.f};
            if(std::max(std::abs(center.x),std::abs(center.y))<50.f)continue;
            const auto rise=[&](int d){return (tile[best+d][3]-tile[best-d][3])/31.875f;};
            const glm::vec2 slope{rise(2)*side/2400.f,rise(2*side)*side/3200.f};
            const float grade=std::sqrt(slope.x*slope.x+slope.y*slope.y);
            if(grade<.064f)continue;
            breakers.push_back({center,slope/grade,std::min(grade/.618f,1.f)});
        }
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
