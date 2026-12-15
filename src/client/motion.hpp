#pragma once
#include "undertow/content.hpp"
#include "view.hpp"
#include <cmath>

namespace undertow {
inline float bodyYaw(const Hunter& p) {
    return p.vault ? std::atan2(p.vaultTo.x-p.vaultFrom.x,p.vaultFrom.z-p.vaultTo.z) : p.yaw;
}
inline float bodyShift(const Hunter& p,float low) {
    const float t=p.vault?1.f-float(p.vault)/vaultTicks:0.f;
    // During a vault the first-person arms and the world rig must agree
    // on the position of the fixed edge under the hands.
    const float planted=glm::smoothstep(.0f,.288f,t)*(1-glm::smoothstep(.60f,.952f,t));
    return (.158f+.16f*low)*(1.f-planted);
}
// Animate the sensor reach on a bounded ramp. The simulation still acts
// on the first valid input, independently of the fingertip position.
inline float sensorLift(float previous,bool aiming,float delta) {
    return glm::clamp(previous+(aiming?4.15f:-4.83f)*delta,0.f,1.f);
}
inline float strideMetres(float speed) {
    return glm::mix(1.38f,2.91f,glm::smoothstep(1.25f,6.65f,speed));
}
inline float strideRate(float speed) { return 6.2831853f*speed/strideMetres(speed); }
Gait planStride(const PoseFrame&,int index,const BindPose&,const World&);
void advanceStride(PoseFrame&,const std::array<BindPose,2>&,const World&,float delta);
// Presentation-only pitch offset after the server confirms a close finish.
float resultPitch(const Match&,int seat,float pitch,float age);
glm::vec4 gloamCoat(const Island&,const Shorebear&,glm::vec4 previous,float delta);
void updateGestures(View& previous,const Match& current,float delta,const World&);
void animate(std::array<glm::mat4,jointCount*3>& palettes,
             const std::array<BindPose,2>& rigs,const View& view,const World& world);
}
