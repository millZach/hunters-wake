#pragma once
#include "undertow/content.hpp"
#include "undertow/surfaces.hpp"
#include <algorithm>
#include <cmath>
#include <glm/vec2.hpp>

namespace undertow::surfaces {
// Project the underside of the station onto the two walkable slabs. Dynamic
// hunters, pickups, recall covers and the disappearing gates are separate
// draws and receive contact shading only while visible in the game.
struct GroundContact {
    glm::vec2 origin,extent;
    float floor;

    void bake(const Scene& scene,unsigned char* output) const {
        using glm::vec2;
        constexpr int n=int(side);
        std::vector<float> mask(n*n),soft(n*n),buffer(n*n);
        const auto grid=[&](Vec3 p) {
            return (vec2(p.x,p.z)-origin)*float(n)/extent-vec2(.5f);
        };
        const auto area=[](vec2 a,vec2 b) {return a.x*b.y-a.y*b.x;};
        const auto draw=scene.draws[Station];
        const auto sample=[&](unsigned j) { return scene.vertices[scene.indices[j]].position; };
        for(auto i=draw.first;i<draw.first+draw.count;i+=3) {
            const auto a=sample(i),b=sample(i+1),c=sample(i+2);
            if(std::min({a.y,b.y,c.y})>floor+2.46f || std::max({a.y,b.y,c.y})<floor+.018f)
                continue;
            const auto p=grid(a),q=grid(b),r=grid(c);
            const float det=area(q-p,r-p);
            if(std::abs(det)<1.e-6f)continue;
            const int x0=int(std::ceil(std::clamp(std::min({p.x,q.x,r.x}),0.f,float(n))));
            const int x1=int(std::floor(std::clamp(std::max({p.x,q.x,r.x}),-1.f,float(n-1))));
            const int y0=int(std::ceil(std::clamp(std::min({p.y,q.y,r.y}),0.f,float(n))));
            const int y1=int(std::floor(std::clamp(std::max({p.y,q.y,r.y}),-1.f,float(n-1))));
            if(x1<x0||y1<y0)continue;
            for(int y=y0;y<=y1;++y) for(int x=x0;x<=x1;++x) {
                const auto d=vec2(x,y)-p;
                const float u=area(d,r-p)/det,v=area(q-p,d)/det;
                if(std::min(u,v)<0.f||u+v>1.f)continue;
                const float h=a.y-floor+u*(b.y-a.y)+v*(c.y-a.y);
                if(h<.018f)continue;
                const float w=std::clamp((2.46f-h)*.521f,0.f,1.f);
                auto& value=mask[y*n+x];
                value=std::max(value,w*w);
            }
        }
        // A pair of box filters approximates a soft triangular falloff at
        // each radius. Physical radii stay constant across both slab extents.
        const auto blur=[&](int stride,int next,int radius) {
            for(int row=0;row<n;++row) {
                const int start=row*next;
                float sum=0;
                for(int j=-radius;j<n;++j) {
                    if(j+radius<n)sum+=mask[start+(j+radius)*stride];
                    if(j-radius>0)sum-=mask[start+(j-radius-1)*stride];
                    if(j>=0)buffer[start+j*stride]=sum/float(2*radius+1);
                }
            }
            buffer.swap(mask);
        };
        for(const auto scale:{vec2(.053f,.54f),vec2(.153f,.32f),vec2(.432f,.178f)}) {
            const float radius=scale.x,weight=scale.y;
            for(int pass=0;pass<2;++pass) {
                blur(1,n,std::max(1,int(std::round(n*radius/extent.x))));
                blur(n,1,std::max(1,int(std::round(n*radius/extent.y))));
            }
            for(int k=0;k<n*n;++k)soft[k]+=weight*mask[k];
        }
        for(int k=0;k<n*n;++k)
            output[k*4]=static_cast<unsigned char>(255.f*std::clamp(1.f-soft[k],.11f,1.f)+.5f);
    }
};
} // namespace undertow::surfaces
