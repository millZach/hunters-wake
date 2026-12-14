#pragma once
#include <algorithm>
#include <array>
#include <cstddef>

namespace undertow::motion {
// Normalised seconds for a one-shot or one cycle for a gait. Each row
// controls three independent channels. Smooth, monotone cubic interpolation
// preserves planted holds, peaks and abrupt changes in direction.
struct Key { float t,a,b,c; };
struct Channels { float a,b,c; };

template<std::size_t N>
Channels sample(const Key (&keys)[N],float t) {
    static_assert(N>=2);
    std::size_t i=0;
    while(i+2<N && t>keys[i+1].t) ++i;
    const auto& p=keys[i?i-1:0];
    const auto& q=keys[i];
    const auto& r=keys[i+1];
    const auto& s=keys[std::min(N-1,i+2)];
    const float h=r.t-q.t;
    const float u=std::clamp((t-q.t)/h,0.f,1.f);
    auto eval=[&](float Key::*k) {
        const float d=(r.*k-q.*k)/h;
        auto slope=[&](float v){return d*v>0.f?2.f*d*v/(d+v):0.f;};
        const float m0=i?slope((q.*k-p.*k)/(q.t-p.t)):0.f;
        const float m1=i+2<N?slope((s.*k-r.*k)/(s.t-r.t)):0.f;
        return q.*k+u*(h*m0+u*(3*(r.*k-q.*k)-h*(2*m0+m1)+
               u*(2*(q.*k-r.*k)+h*(m0+m1))));
    };
    return {eval(&Key::a),eval(&Key::b),eval(&Key::c)};
}

// Heel lift (metres), toe pitch (radians) and relative forward travel.
// The stance segment itself is always constrained to the ground.
inline constexpr Key walk[]={
    {0,0,0,-1},{.14f,.044f,-.33f,-.943f},{.32f,.101f,-.51f,-.56f},
    {.58f,.122f,-.18f,.239f},{.79f,.079f,.091f,.848f},
    {.944f,.021f,.102f,.998f},{1,0,0,1}};
inline constexpr Key sprint[]={
    {0,0,0,-1},{.13f,.123f,-.68f,-1.041f},{.34f,.318f,-.93f,-.626f},
    {.54f,.231f,-.44f,.274f},{.75f,.147f,-.08f,.91f},
    {.91f,.061f,.076f,1.038f},{1,0,0,1}};
// Body compression, pelvic yaw and shoulder counter-rotation.
inline constexpr Key weight[]={
    {0,.012f,-.108f,.136f},{.085f,.041f,-.066f,.096f},
    {.26f,.003f,.021f,-.028f},{.39f,0,.097f,-.112f},
    {.5f,.012f,.108f,-.136f},{.585f,.041f,.066f,-.096f},
    {.76f,.003f,-.021f,.028f},{.89f,0,-.097f,.112f},{1,.012f,-.108f,.136f}};
// Reach, crouch and turn. The shoulder leads the wrist when collecting.
// Deployment starts against the body and unfurls away from it.
inline constexpr Key pickup[]={
    {0,0,0,0},{.123f,.233f,.205f,-.014f},{.266f,.724f,.553f,.094f},
    {.397f,.983f,.293f,.064f},{.576f,1,.068f,-.027f},{.692f,.891f,0,-.035f},
    {.878f,.303f,0,-.019f},{1,0,0,0}};
inline constexpr Key unfold[]={
    {0,0,0,0},{.132f,.237f,.06f,-.064f},{.316f,.876f,.129f,-.083f},
    {.464f,1,.129f,.055f},{.606f,.941f,.091f,.103f},{.748f,.67f,.048f,.066f},
    {.899f,.182f,.0f,.013f},{1,0,0,0}};
inline constexpr Key setDown[]={
    {0,0,0,0},{.135f,.231f,.064f,-.068f},{.307f,.831f,.051f,-.091f},
    {.432f,1,.138f,.031f},{.626f,.861f,.43f,.11f},{.843f,.321f,.174f,.05f},{1,0,0,0}};
// Reach phase drives the leading hand, shoulder and counter-arm. The
// shoulder starts first. The hand opens out of a short loaded stance.
inline constexpr Key intercept[]={
    {0,0,0,0},{.09f,.035f,.17f,.09f},{.25f,.20f,.42f,.41f},
    {.52f,.571f,.78f,.72f},{.79f,.876f,.974f,.92f},{1,1,1,1}};
// One palm meets the reaching wrist. The other comes across the ribs
// and the shoulder turns inward. Release follows the same hand paths.
inline constexpr Key protect[]={
    {0,0,0,0},{.082f,.014f,.05f,.073f},{.27f,.235f,.358f,.241f},
    {.58f,.675f,.75f,.61f},{.815f,.926f,.956f,.877f},{1,1,1,1}};
// Reach hold, struck shoulder flex and weight shift. Keep the contact frame
// legible while the opponent stabilises and the outstretched arm retracts.
inline constexpr Key finish[]={
    {0,1,0,0},{.083f,.99f,.64f,.35f},{.172f,.962f,1,1},
    {.34f,.643f,.516f,.87f},{.573f,.127f,.157f,.33f},
    {.822f,0,.229f,.116f},{1,0,.16f,.084f}};
// A lost hunt. Hips give way, the torso pitches after them, then the
// hands brace. Keep the lowered resting pose until the next round.
inline constexpr Key stagger[]={
    {0,0,0,0},{.157f,0,0,0},{.269f,.063f,.041f,.018f},
    {.409f,.333f,.212f,.224f},{.614f,.936f,.769f,.846f},
    {.737f,1,1,1},{.89f,.925f,.864f,.948f},{1.27f,.957f,.905f,.975f}};
// Grip the cargo, tuck the leading knee and recover upright on top.
inline constexpr Key vault[]={
    {0,0,0,0},{.074f,.69f,.27f,.031f},{.14f,1,.38f,.055f},
    {.361f,1,.679f,.32f},{.549f,1,.955f,.95f},{.642f,.83f,1,1},
    {.78f,.0f,.68f,.741f},{.919f,0,.31f,.27f},{1,0,0,0}};
// The reappearing hunter checks the right wrist, turns it over, then
// sweeps the hand away. A shorter check precedes the end of protection.
inline constexpr Key reform[]={
    {0,0,0,0},{.099f,.392f,.287f,.25f},{.224f,.965f,.875f,.09f},
    {.31f,1,1,0},{.491f,.97f,.619f,.37f},{.656f,.74f,.191f,.866f},
    {.93f,0,0,1},{3.32f,0,0,0},{3.56f,.938f,.651f,.31f},
    {3.713f,.965f,.362f,.475f},{4,0,0,1}};
// Mantle clears both arms to cast its veil, then draws the elbows back.
inline constexpr Key veil[]={
    {0,0,0,0},{.081f,.235f,-.17f,.08f},{.237f,1,.57f,.82f},
    {.407f,.79f,.32f,1},{.644f,.36f,.07f,.63f},{1,0,0,0}};
} // namespace undertow::motion
