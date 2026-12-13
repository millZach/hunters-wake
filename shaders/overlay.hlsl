#include "common.hlsli"

struct UiInput {
    [[vk::location(0)]] float2 pos:POSITION;
    [[vk::location(1)]] float2 uv:TEXCOORD0;
    [[vk::location(2)]] float4 color:COLOR0;
};
struct UiVarying {float4 p:SV_Position;float2 uv:TEXCOORD0;float4 color:COLOR0;};
UiVarying overlayVS(UiInput i) {
    UiVarying o;
    o.p=float4(i.pos/f.screen.xy*2-1,0,1);
    o.uv=i.uv;
    o.color=i.color;
    return o;
}
float4 overlayPS(UiVarying i):SV_Target {
    float coverage=letters.SampleLevel(clampSampler,i.uv,0);
    return float4(i.color.rgb,i.color.a*coverage);
}
