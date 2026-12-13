#include "common.hlsli"

struct Water {float4 h:SV_Position;float3 p:TEXCOORD0;};
Water waterVS(uint vertex:SV_VertexID) {
    const float2 corner[6]={float2(-1,-1),float2(1,-1),float2(1,1),
                            float2(-1,-1),float2(1,1),float2(-1,1)};
    float2 p=corner[vertex]*195;
    Water o;
    o.p=float3(p.x,f.screen.z,p.y);
    o.h=mul(f.viewProj,float4(o.p,1));
    return o;
}
float2 impact(float2 where,float time) {
    float2 cell=floor(where);
    float4 seed=grain4(cell);
    float2 d=frac(where)-lerp(.26,.74,seed.xy);
    float a=frac(time*1.86+seed.w);
    float r=length(d);
    float pulse=exp(-abs(r-.36*a)*61.)*sin((r-.36*a)*149);
    return d*(1-a)*pulse;
}
float4 waterPS(Water i):SV_Target {
    float3 p=i.p, V=normalize(f.eyeTime.xyz-p);
    float dist=length(f.eyeTime.xyz-p);
    float time=f.eyeTime.w;
    float2 uv=i.h.xy/f.screen.xy;
    float2 q=p.xz;
    float4 swell=grain4(q*float2(.86,1.43)+float2(.49,.63)*time);
    float4 waves=grain4(q*float2(2.78,5.4)+float2(.2,-.78)*time+swell.rg);
    float4 small=grain4(q*float2(12,22)-float2(1.9,.52)*time);
    float rippled=(1.-smoothstep(10,36,dist));
    float2 drops=impact(q*2.9,time)+impact(q*4.2+7.65,time*1.26);
    float2 offset=(swell.rg-.5)*.081+(waves.rg-.5)*.106+((small.rg-.5)*.041+drops*.55)*rippled;
    float sheltered=indoor(p);
    offset*=1-.62*sheltered;
    float3 N=normalize(float3(offset.x,1,offset.y));
    float angle=saturate(dot(V,N));
    float fres=.09+.84*pow(1.-angle,3.04);
    float2 delta=offset*float2(.38,.62)*(.47+.53*rippled);
    float3 refl=reflectionMap.SampleLevel(clampSampler,uv+delta,0).rgb;
    float3 b=reflectionMap.SampleLevel(clampSampler,uv+delta*.81,0).rgb;
    refl=lerp(refl,b,.34);
    float shade=visibility(p,N);
    float crest=smoothstep(.59,.91,.43*waves.y+.57*swell.w);
    float3 deep=float3(.049,.17,.194);
    float3 shallows=float3(.088,.405,.403);
    float nearQuay=smoothstep(-22,-12,p.x)*(1-smoothstep(21,32,abs(p.z)));
    float3 water=lerp(deep,shallows,saturate(.3*waves.w+nearQuay*.53+.13*crest));
    water*=.58+.51*shade-.36*sheltered;
    water+=.45*lamps(p);
    float3 color=lerp(water,refl,saturate(fres+.093));
    float shine=pow(saturate(dot(normalize(f.sun.xyz+V),N)),120);
    color+=light*shine*shade*.72+(.019+crest*.04)*small.r;
    float wetEdge=exp(-abs(p.x+15.)*2.41);
    float stairs=length(float2(max(0,abs(p.x-1.8)-1.87),abs(abs(p.z+2)-12+2.22*f.screen.z)));
    wetEdge+=exp(-5*stairs);
    float foam=smoothstep(.31,.76,.53*waves.b+.47*small.g);
    color=lerp(color,float3(.77,.838,.811),saturate(wetEdge*foam*.72));
    if(f.contact.w>.5 && abs(p.y-f.contact.y)<1) {
        float d=length(p.xz-f.contact.xz);
        color*=1-.54*exp(-4*d);
        color+=.067*smoothstep(.76,1,sin((d-time)*26))*exp(-.95*d);
    }
    return float4(sceneTint(fogAt(p,color,dist),uv),1);
}
