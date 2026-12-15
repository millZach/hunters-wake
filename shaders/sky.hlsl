#include "common.hlsli"

struct Sky {float4 h:SV_Position;float3 ray:TEXCOORD0;};
Sky skyVS(uint id:SV_VertexID) {
    Sky o;
    float2 xy=float2((id<<1)&2,id&2)*2-1;
    o.h=float4(xy,1,1);
    float4 q=mul(f.invViewProj,float4(xy,.5,1));
    o.ray=q.xyz/q.w-f.eyeTime.xyz;
    if(item.animation.x>.5) o.ray.y=-o.ray.y;
    return o;
}
float4 skyPS(Sky i):SV_Target {
    float3 v=normalize(i.ray);
    float h=max(.012,v.y);
    float wind=f.eyeTime.w*.031;
    float2 uv=v.xz/(h+.12)*1.53+float2(wind,wind*.27);
    float aloft=bandNoise(uv);
    float bank=bandNoise(2.4*uv+aloft*2.+1.7);
    float cirrus=bandNoise(uv*7.5+.27*wind);
    float gap=smoothstep(.3,.78,.33*bank+.58*aloft+.09*cirrus);
    float3 high=toDisplay(radiance(v))*(.727+.448*gap);
    float approach=smoothstep(-.08,.84,dot(normalize(float3(-.42,.223,-.88)),v));
    high+=float3(.079,.087,.092)*approach*gap;
    high+=.045*pow(max(0,dot(v,f.sun.xyz)),4)*float3(1,.963,.874);
    float3 col=lerp(float3(.693,.758,.795),high,smoothstep(.09,.51,h));
    col+=.031*(cirrus-.5);
    if(f.field.w>.5) {
        float ray=saturate(dot(v,f.sun.xyz));
        float gapLight=1.-.82*smoothstep(.58,1.46,f.sun.w);
        col+=float3(.393,.293,.121)*pow(ray,6.)*gapLight*(.34+.97*gap);
        col+=float3(.501,.427,.309)*pow(ray,26.)*gapLight*smoothstep(.18,.77,gap);
    }
    if (item.animation.x<.5) col=sceneTint(col,i.h.xy/f.screen.xy);
    return float4(toLinear(col),1);
}
