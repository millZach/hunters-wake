#pragma once
#include "undertow/content.hpp"
#include "view.hpp"
#include <cmath>

namespace undertow {
inline float bodyYaw(const Hunter& p) {
    return p.vault ? std::atan2(p.vaultTo.x-p.vaultFrom.x,p.vaultFrom.z-p.vaultTo.z) : p.yaw;
}
inline float bodyShift(const Hunter& p,float low) {
    const float tuck=p.vault?std::sin(float(p.vault)*3.14159265f/vaultTicks):0.f;
    return .158f+.16f*low-.115f*tuck;
}
inline float strideMetres(float speed) {
    return glm::mix(1.38f,2.91f,glm::smoothstep(1.25f,6.65f,speed));
}
inline float strideRate(float speed) { return 6.2831853f*speed/strideMetres(speed); }
Gait planStride(const PoseFrame&,int index,const BindPose&,const World&);
void advanceStride(PoseFrame&,const std::array<BindPose,2>&,const World&,float delta);
// Presentation-only pitch offset after the server confirms a close finish.
float resultPitch(const Match&,int seat,float pitch,float age);
void updateGestures(View& previous,const Match& current,float delta,const World&);
void animate(std::array<glm::mat4,jointCount*3>& palettes,
             const std::array<BindPose,2>& rigs,const View& view,const World& world);
}
