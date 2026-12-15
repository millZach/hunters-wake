#pragma once
#include "undertow/content.hpp"
#include "undertow/island.hpp"
#include <glm/geometric.hpp>
#include <cmath>

namespace undertow::woodland {
// Erosion leaves flattened stones in drifts, with the larger pieces at
// the water's edge. They sit on the bed itself, below the motor step.
inline void shingle(Scene& scene,const Island& land,std::vector<std::uint32_t>& ids) {
    using glm::vec3;
    std::uint32_t seed=47271;
    auto rnd=[&]() {seed=seed*1664525u+1013904223u;return (seed>>8)*(1.f/16777216.f);};
    auto pebble=[&](vec3 pos,float width,float height) {
        const float yaw=6.2831853f*rnd(),ca=std::cos(yaw),sa=std::sin(yaw);
        const float depth=width*(.53f+.38f*rnd());
        const auto first=std::uint32_t(scene.vertices.size());
        const unsigned rgb=std::array{0x726657,0x575756,0x584f42,0x716f65,0x807e6f}[unsigned(5*rnd())];
        constexpr int sides=8;
        const float tilt=(rnd()-.5f)*.56f;
        for(int ring=0;ring<4;++ring)for(int j=0;j<sides;++j) {
            const float spin=j*.78539816f+.14f*rnd();
            const float r=std::array{.79f,1.f,.76f,.34f}[ring]*(.85f+.226f*rnd());
            const float h=std::array{-1.17f,.088f,.709f,.934f}[ring];
            const float x=r*std::cos(spin),z=r*std::sin(spin);
            vec3 p{x*ca*width+z*sa*depth,height*(h+.15f*rnd()+tilt*x),z*ca*depth-x*sa*width};
            const auto n=glm::normalize(vec3{p.x/(width*width),(h+.11f)/height,p.z/(depth*depth)});
            p+=pos;
            scene.vertices.push_back({{p.x,p.y,p.z},{n.x,n.y,n.z},0xff000000u|rgb,4});
            const auto a=first+ring*sides+j,b=first+ring*sides+(j+1)%sides;
            if(ring<3)ids.insert(ids.end(),{a,a+sides,b,b,a+sides,b+sides});
            else if(j>0&&j<sides-1)ids.insert(ids.end(),{first+3*sides,b,a});
        }
    };
    for(int i=0;i<476;++i) {
        const float x=37.f-162.f*rnd();
        const auto [z,level,half]=Island::runoff(x);
        const auto side=rnd()>.5f?1.f:-1.f;
        const float center=z+side*(i%4?half*(.72f+.73f*rnd()):half*rnd());
        const float base=.11f+.42f*rnd();
        const float reach=i%4?1.44f:.59f;
        for(int j=0;j<7;++j) {
            const float px=x+(rnd()-.5f)*2.65f,pz=center+reach*(rnd()-.5f);
            const float h=land.soil(px,pz);
            if(h>level+.85f||land.cliff(px,pz))continue;
            const float w=base*(j==0?1.13f:.16f+.82f*rnd());
            pebble({px,h-w*.19f,pz},w,std::min(.22f,w*(.31f+.45f*rnd())));
        }
    }
}

// Append a strip to the same spatial batches as the local terrain. Both
// sides of a seam share position and velocity, even where the bed bends.
inline void streams(Scene& scene,std::vector<std::uint32_t>& ids) {
    using glm::vec3;
    auto strip=[&](unsigned kind,int length,int across,auto point) {
        const auto start=std::uint32_t(scene.vertices.size());
        for(int i=0;i<=length;++i)for(int j=0;j<=across;++j) {
            const float t=float(i)/length,u=float(j)/across;
            const auto p=point(t,u);
            const auto lateral=point(t,u+.001f)-point(t,u-.001f);
            const auto motion=point(t+.0003f,u)-point(t-.0003f,u);
            const auto n=glm::normalize(glm::cross(lateral,motion));
            const auto a=start+i*(across+1)+j;
            Vertex v{{p.x,p.y,p.z},{n.x,n.y,n.z},0xffb1d2d5u,kind};
            v.uv={std::uint16_t(u*65535.f),std::uint16_t(t*65535.f)};
            scene.vertices.push_back(v);
            if(i<length&&j<across) {
                const auto b=a+across+1;
                ids.insert(ids.end(),{a,a+1,b,b,a+1,b+1});
            }
        }
    };
    strip(65,340,10,[](float t,float u) {
        const float x=-128.f+t*170.f;
        const auto [z,level,half]=Island::runoff(x);
        const float side=2*u-1;
        return vec3(x,level-.065f*side*side+.026f*std::sin(x*1.4f+9.f*u),z+side*(half+1.15f));
    });
    // A separate travel time for each vein gives the cascade depth.
    // The curtain leaves the lip horizontally, accelerates downwards
    // and flares into a turbulent skirt in the basin.
    struct Sheet {float offset,width,run;};
    constexpr Sheet streams[]{
        {-1.48f,.67f,9.88f},{-.238f,1.558f,12.27f},{.761f,.871f,13.78f},
        {2.01f,.276f,10.37f},{-2.31f,.137f,9.48f},{-.947f,.292f,15.03f},
        {.469f,.306f,15.74f},{2.91f,.125f,9.6f},{1.561f,.28f,11.38f}
    };
    for(auto [offset,width,run]:streams) {
        strip(66,60,10,[=](float t,float u) {
            const float q=2*u-1;
            const float curl=std::sin(t*9.f+offset*2.f);
            const float jet=std::sin(5.79f*q+offset)+.63f*std::sin(12.3f*q-offset*.35f);
            const float x=-134.33f+t*(run+.62f*jet)+.29f*curl;
            const float y=91.38f-54.54f*t*t+.057f*jet;
            const float z=72.f+offset*(.926f+.68f*t*t)+q*width*(.592f-.33f*t+.68f*t*t*t);
            return vec3(x,y,z+t*(.32f*curl+.28f*std::sin(22*t-offset*3.f)));
        });
    }
}
} // namespace undertow::woodland
