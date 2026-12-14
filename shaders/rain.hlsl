#include "common.hlsli"

struct Rain {float4 h:SV_Position;float a:TEXCOORD0;};
float rand1(float n) {
    float x=frac(n*.1031);
    x*=x+33.33;
    return frac(x*(x+x));
}
Rain rainVS(uint n:SV_VertexID) {
    const float2 strip[6]={float2(-1,0),float2(1,0),float2(1,1),
                           float2(1,1),float2(-1,1),float2(-1,0)};
    float id=n/6;
    float2 vertex=strip[n%6];
    float3 seed=float3(rand1(id+1),rand1(id+4221),rand1(id+15213));
    float3 delta=float3(1.065,-12.8,.49);
    float3 world=seed*float3(32,19,32)+delta*f.eyeTime.w*(.85+seed.z*.28);
    float3 rel=(frac((world-f.eyeTime.xyz)/float3(32,19,32)+.5)-.5)*float3(32,19,32);
    float3 p=f.eyeTime.xyz+rel;
    float3 tail=p-delta*(.009+.011*seed.x)*vertex.y;
    Rain o;
    o.h=mul(f.viewProj,float4(tail,1));
    o.h.x+=vertex.x*(.96+seed.y*.66)*o.h.w/f.screen.x;
    float d=length(rel);
    float cover=indoor(p);
    o.a=(.12+seed.z*.17)*(.47+.53*vertex.y)*(1-cover)*smoothstep(.42,2,d)*(1-smoothstep(9,17,d));
    o.a*=step(f.screen.z,p.y)*f.sun.w;
    return o;
}
float4 rainPS(Rain i):SV_Target {return float4(.51,.653,.79,i.a*.83);}
