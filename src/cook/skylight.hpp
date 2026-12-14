#pragma once
#include "undertow/content.hpp"
#include "undertow/surfaces.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <glm/glm.hpp>
#include <numbers>
#include <vector>

namespace undertow::surfaces {
// Incoming overcast light at one-third-metre spacing. Rasterize only the
// permanent station, including the actual stairs, piers and shed roofs.
// Keep the field separate from both the moving shadows and local lamps.
class Skylight {
    using V=glm::vec3;
    using I=glm::ivec3;
    static constexpr int pad=97, nx=120, nz=144, levels=20;
    static constexpr I size{nx*2+2*pad,levels*2+pad,nz*2+2*pad};
    static constexpr int index(int x,int y,int z) {return x+size.x*(z+size.z*y);}
    static constexpr int at(int x,int y,int z) {return x+nx*(z+nz*y);}
    std::vector<unsigned char> solid;
    static V grid(Vec3 p) {
        return (V(p.x,p.y,p.z)+V(17,0,26))*6.f+V(pad,0,pad);
    }

    void triangle(V a,V b,V c) {
        const V lo=glm::min(glm::min(a,b),c),hi=glm::max(glm::max(a,b),c);
        if(glm::any(glm::lessThan(hi,V(0))) || glm::any(glm::greaterThanEqual(lo,V(size))))return;
        const V u=b-a,v=c-a,n=glm::abs(glm::cross(u,v));
        const int w=n.y>n.x?(n.y>n.z?1:2):(n.x>n.z?0:2);
        if(n[w]<.006f)return;
        const int i=(w+1)%3,j=(w+2)%3;
        const float inv=1.f/(u[i]*v[j]-u[j]*v[i]);
        const I first=I(glm::ceil(glm::max(lo,V(0))));
        const I last=I(glm::floor(glm::min(hi,V(size-1))));
        I p{};
        for(p[i]=first[i];p[i]<=last[i];++p[i])for(p[j]=first[j];p[j]<=last[j];++p[j]) {
            const float x=p[i]-a[i],y=p[j]-a[j];
            const float s=(x*v[j]-y*v[i])*inv,t=(y*u[i]-x*u[j])*inv;
            if(s<-.0001f||t<-.0001f||s+t>1.0001f)continue;
            p[w]=int(std::round(a[w]+s*u[w]+t*v[w]));
            if(p[w]>=0&&p[w]<size[w])solid[index(p.x,p.y,p.z)]=1;
        }
    }

    struct Ray {
        V direction;
        std::array<int,pad-1> offsets;
    };
    // Paired azimuths give zero horizontal bias in open sky. Use the same
    // rays at every point to avoid a changing noise pattern in motion.
    static auto directions() {
        constexpr int pairs=40;
        std::array<Ray,2*pairs> rays;
        for(int y=0;y<pairs;++y)for(int i=0;i<2;++i) {
            auto& ray=rays[y*2+i];
            const float h=(y+.5f)/float(pairs),r=std::sqrt(1.f-h*h);
            const float a=(i+.618034f*y)*std::numbers::pi_v<float>;
            ray.direction={r*std::cos(a),h,r*std::sin(a)};
            for(int k=1;k<pad;++k) {
                const I p=I(glm::round(ray.direction*float(k)));
                ray.offsets[k-1]=index(p.x,p.y,p.z);
            }
        }
        return rays;
    }

public:
    std::vector<unsigned char> bake(const Scene& scene) {
        static_assert(skyFieldW==4*nx && skyFieldH==5*nz && levels==20);
        solid.assign(size.x*size.y*size.z,0);
        const auto draw=scene.draws[Station];
        const auto point=[&](unsigned j){return grid(scene.vertices[scene.indices[j]].position);};
        for(auto i=draw.first;i<draw.first+draw.count;i+=3)
            triangle(point(i),point(i+1),point(i+2));

        const auto rays=directions();
        std::vector<V> probes(nx*nz*levels);
        for(int y=0;y<levels;++y)for(int z=0;z<nz;++z)for(int x=0;x<nx;++x) {
            // Every ray stays within the permanent apron around the volume.
            const auto center=index(2*x+1+pad,2*y+1,2*z+1+pad);
            V incoming(0);
            for(const auto& ray:rays) {
                int distance=0;
                for(const auto offset:ray.offsets) {
                    if(solid[center+offset])break;
                    ++distance;
                }
                // Fade the outer two metres so distant obstruction changes
                // gradually. Retain both lateral moments of the visible sky.
                const float visibility=glm::smoothstep(float(pad-13),float(pad-1),float(distance));
                incoming+=V(visibility,visibility*ray.direction.x,visibility*ray.direction.z);
            }
            probes[at(x,y,z)]=incoming/float(rays.size());
        }
        // A small separable filter integrates over the footprint of a
        // probe. On the ground gather a second, wider diffuse return.
        auto scratch=probes;
        for(int axis:{1,nx,nx*nz}) {
            for(int y=0;y<levels;++y)for(int z=0;z<nz;++z)for(int x=0;x<nx;++x) {
                const int i=at(x,y,z);
                const int c=axis==1?x:axis==nx?z:y,end=axis==1?nx:axis==nx?nz:levels;
                const auto a=probes[c?i-axis:i],b=probes[c+1<end?i+axis:i];
                scratch[i]=.6f*probes[i]+.2f*(a+b);
            }
            probes.swap(scratch);
        }
        std::vector<unsigned char> field(skyFieldW*skyFieldH*4);
        const auto unorm=[](float v) {return static_cast<unsigned char>(std::round(255.f*std::clamp(v,0.f,1.f)));};
        for(int z=0;z<nz;++z)for(int x=0;x<nx;++x) {
            float floorReturn=0,weight=0;
            for(int dz=-6;dz<=6;++dz)for(int dx=-6;dx<=6;++dx) {
                const float w=1.f/(4.f+float(dx*dx+dz*dz));
                floorReturn+=w*probes[at(std::clamp(x+dx,0,nx-1),0,std::clamp(z+dz,0,nz-1))].x;
                weight+=w;
            }
            for(int y=0;y<levels;++y) {
                const unsigned texel=(x+(y%4)*nx)+(z+(y/4)*nz)*skyFieldW;
                const V p=probes[at(x,y,z)];
                field[4*texel]=unorm(p.x);
                field[4*texel+1]=unorm(.5f+1.5f*p.y);
                field[4*texel+2]=unorm(.5f+1.5f*p.z);
                field[4*texel+3]=unorm(floorReturn/weight);
            }
        }
        return field;
    }
};
} // namespace undertow::surfaces
