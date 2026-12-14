#pragma once
#include "undertow/content.hpp"
#include "view.hpp"

namespace undertow {
inline float strideMetres(float speed) {
    return glm::mix(1.38f,2.91f,glm::smoothstep(1.25f,6.65f,speed));
}
inline float strideRate(float speed) { return 6.2831853f*speed/strideMetres(speed); }
void updateGestures(View& previous,const Match& current,float delta,const World&);
void animate(std::array<glm::mat4,jointCount*2>& palettes,
             const std::array<BindPose,2>& rigs,const View& view,const World& world);
}
