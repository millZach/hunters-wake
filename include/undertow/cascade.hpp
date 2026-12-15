#pragma once
#include "undertow/world.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace undertow::cascade {
// Successive landings are the next outlets. Keep these control points
// shared between the terrain survey, surface meshes and ballistic spray.
struct Drop {
    Vec3 lip,foot;
    float half,split;
};
inline constexpr std::array<Drop,4> drops{{
    {{-147.02f,90.84f,67.17f},{-142.54f,74.72f,68.33f},2.08f,-.81f},
    {{-140.36f,74.72f,69.82f},{-136.68f,58.51f,72.23f},4.19f,.394f},
    {{-134.24f,58.51f,74.99f},{-130.76f,50.72f,75.86f},3.78f,-.47f},
    {{-127.91f,50.72f,73.93f},{-123.87f,39.988f,72.01f},5.86f,.267f}
}};
inline float ramp(float a,float b,float x) {
    float t=std::clamp((x-a)/(b-a),0.f,1.f);
    return t*t*(3.f-2.f*t);
}
inline float sine(float x){return float(std::sin(double(x)));}
inline float lipOffset(float z) {
    return .137f*sine(1.42f*z)+.118f*sine(3.18f*z+.69f)+.053f*sine(4.37f*z);
}
// A shelf has both a deep catching basin and a shallow ledge. Its
// eroded notch widens around the preceding fall before turning away.
inline float center(float x,int i) {
    const Drop& d=drops[i];
    auto p=i?drops[i-1].foot:Vec3{-155.f,91.5f,73.8f};
    return std::lerp(p.z,d.lip.z,ramp(p.x-.38f,d.lip.x-.28f,x));
}
inline float width(float x,int i) {
    const Drop& d=drops[i];
    return d.half+(i?1.58f:1.16f)*(1.f-ramp(d.lip.x-3.f,d.lip.x-.28f,x));
}
inline float influence(float x,float z) {
    const float border=std::abs(z-72.f+.74f*sine(x*.783f));
    return ramp(-158.f,-151.f,x)*(1.f-ramp(-126.4f,-125.95f,x))*(1.f-ramp(9.5f,20.5f,border));
}
inline float bed(float x,float z) {
    float h=drops[0].lip.y+.097f*std::max(0.f,drops[0].lip.x-x);
    // The feeder emerges from a cleft in the headwall. Blend the old
    // and new shore profiles on the way down the face, so widening a
    // basin never introduces a vertical seam in the wall.
    h+=3.75f*(1.f-ramp(-154.1f,-152.16f,x));
    const float shoulder=1.26f+.296f*sine(z*1.38f+x*.14f)+.261f*sine(x*2.21f-z*.69f);
    const float offset=lipOffset(z);
    float rim=0.f,blend=1.f;
    for(int i=0;i<int(drops.size());++i) {
        const auto d=drops[i];
        const float dx=x-d.lip.x;
        const float bank=std::abs(z-center(x,i))-width(x,i);
        const float t=ramp(-.16f,1.34f,dx-offset-.67f*ramp(.0f,4.5f,bank));
        h-=(d.lip.y-d.foot.y)*t;
        const float rock=ramp(-.65f,1.52f,bank);
        const float notch=std::abs(z-(d.lip.z+d.half*d.split));
        const float tooth=(1.f-ramp(.044f,d.half*.263f,notch))*(1.f-ramp(.4f,1.58f,std::abs(dx)));
        rim=std::lerp(rim,shoulder*rock+tooth*(d.half>5.f?1.14f:.646f)+std::max(0.f,bank-.53f)*.371f,blend);
        blend=ramp(.51f,2.72f,dx-offset);
        if(blend==0.f)break;
    }
    return h-.51f+rim*(1.f-blend);
}
} // namespace undertow::cascade
