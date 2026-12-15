#pragma once
#include "undertow/content.hpp"
#include "undertow/foliage.hpp"
#include <algorithm>
#include <cmath>

namespace undertow::foliage {
// Mean alpha of the scanned pine sprig in 8 x 16 tiles after the taper
// in needles(). The wide transparent edges and bare stem contribute very
// little. Rounded to percent so building a server needs no image library.
inline float opacity(int asset,float u,float v) {
    if(asset>=9)return asset<11?.42f:.62f; // bracken and brush
    // Full boughs are stored horizontally, in texels [304,992) x [544,992).
    // These are the mean alpha percentages in 43 by 56 texel blocks.
    if(v>.5f) {
        constexpr int fan[8][16]{
            {0,0,0,0,8,1,0,0,0,0,0,0,0,0,0,0},
            {0,0,0,16,87,43,11,13,11,14,0,0,0,0,0,0},
            {0,0,0,41,88,81,84,73,69,67,17,20,59,20,16,1},
            {11,14,28,34,27,31,36,44,37,31,13,67,83,68,73,27},
            {8,6,14,21,21,23,50,55,51,56,39,43,67,79,63,28},
            {0,0,1,68,81,26,45,87,45,83,81,77,52,51,1,0},
            {0,0,12,69,39,1,19,40,10,11,12,6,2,0,0,0},
            {0,0,7,12,0,0,0,0,0,0,0,0,0,0,0,0},
        };
        return .01f*fan[std::clamp(int((v*1024-544)/56),0,7)][std::clamp(int((u*1024-304)/43),0,15)];
    }
    constexpr int coverage[16][8]{
        {0,0,1,9,1,1,0,0}, {0,11,33,31,11,17,6,0}, {0,39,75,73,46,58,59,3}, {0,23,64,70,91,63,70,11},
        {3,52,51,92,70,65,14,0}, {4,28,73,68,95,22,37,9}, {3,21,27,82,84,52,47,0}, {0,15,38,49,83,47,4,0},
        {0,12,45,70,65,37,0,0}, {0,8,34,77,85,18,0,0}, {0,0,0,5,60,4,0,0}, {0,0,1,21,51,3,0,0},
        {0,0,0,7,47,0,0,0}, {0,0,0,0,44,0,0,0}, {0,0,0,0,47,0,0,0}, {0,0,0,0,29,0,0,0}
    };
    return .01f*coverage[std::clamp(int((v-.031f)*16/.414f),0,15)][std::clamp(int((u-.014f)*8/.218f),0,7)];
}
inline void bake(World& w,const Scene& scene) {
    constexpr Asset meshes[]{Fir0N,Fir1N,Fir2N,Cedar0N,Cedar1N,Cedar2N,Pine0N,Pine1N,Pine2N,
                             BrackenA,BrackenB,BrushA,BrushB};
    w.leafArea.resize(bytes);
    for(int asset=0;asset<13;++asset) {
        const Grid g=asset<9?crown:shrub;
        const Draw draw=scene.draws[meshes[asset]];
        std::vector<float> field(g.size());
        for(unsigned i=draw.first;i<draw.first+draw.count;i+=3) {
            auto vertex=[&](int j)->const Vertex& {return scene.vertices[scene.indices[i+j]];};
            const auto& a=vertex(0);const auto& b=vertex(1);const auto& c=vertex(2);
            auto sub=[](Vec3 p,Vec3 q){return Vec3{p.x-q.x,p.y-q.y,p.z-q.z};};
            auto len=[](Vec3 p){return std::sqrt(p.x*p.x+p.y*p.y+p.z*p.z);};
            const Vec3 ab=sub(b.position,a.position),ac=sub(c.position,a.position);
            const float area=.5f*len({ab.y*ac.z-ab.z*ac.y,ab.z*ac.x-ab.x*ac.z,ab.x*ac.y-ab.y*ac.x});
            const int n=std::clamp(int(4.f*std::max(len(ab),len(ac))/g.pitch)+1,3,128);
            // Subdivide into n^2 equal-area triangles. The mean projected
            // area of a randomly oriented leaf is half its surface area.
            const float weight=.5f*area/(n*n*g.pitch*g.pitch);
            auto sample=[&](float u,float v) {
                const Vec3 p{a.position.x+u*ab.x+v*ac.x,a.position.y+u*ab.y+v*ac.y,a.position.z+u*ab.z+v*ac.z};
                const int x=int(p.x/g.pitch+g.edge*.5f),z=int(p.z/g.pitch+g.edge*.5f),y=int(p.y/g.pitch);
                if(x<0||z<0||y<0||x>=g.edge||z>=g.edge||y>=g.levels)return;
                auto uv=[&](int k){return ((1-u-v)*a.uv[k]+u*b.uv[k]+v*c.uv[k])/65535.f;};
                field[g.index(x,y,z)]+=weight*opacity(asset,uv(0),uv(1));
            };
            for(int row=0;row<n;++row)for(int col=0;col<n-row;++col) {
                sample((row+1.f/3)/n,(col+1.f/3)/n);
                if(col+row+1<n)sample((row+2.f/3)/n,(col+2.f/3)/n);
            }
        }
        for(int j=0;j<g.size();++j)
            w.leafArea[start(asset)+j]=std::uint8_t(std::min(255.f,field[j]*units+.5f));
    }
}
}
