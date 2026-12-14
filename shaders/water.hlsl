#include "common.hlsli"

struct Water {float4 h:SV_Position;float3 p:TEXCOORD0;};
Water waterVS(uint vertex:SV_VertexID) {
    const float2 corner[6]={float2(-1,-1),float2(1,-1),float2(1,1),
                            float2(-1,-1),float2(1,1),float2(-1,1)};
    uint index=vertex/6;
    float2 cell=float2(index%160,index/160)+(corner[vertex%6]+1)*.5;
    float2 t=(cell-80.)/80.;
    float2 p=t*(27.+165.*t*t);
    float energy=lerp(.017,.15,smoothstep(13.,47.,max(abs(p.x-2),abs(p.y+2))));
    float crest=sin(dot(p,float2(.53,.83))+.95*f.eyeTime.w)*.62+
                sin(dot(p,float2(-1.4,.41))-1.58*f.eyeTime.w)*.38;
    Water o;
    o.p=float3(p.x,f.screen.z+crest*energy,p.y);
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
float3 wake(float2 q,float2 origin,float4 flow) {
    float2 d=q-origin;
    float speed=length(flow.xy);
    float2 forward=flow.xy/max(.02,speed);
    float v=-dot(d,forward);
    float side=abs(dot(d,float2(-forward.y,forward.x)));
    float dist=length(d);
    float tail=exp(-.9*abs(v)-9.*abs(side-.32-.38*v))*smoothstep(-.4,.15,v);
    float crest=sin(dist*22.-f.eyeTime.w*11.)*exp(-1.9*abs(dist-.35));
    float fade=flow.w*step(flow.z+.013,f.screen.z)*saturate(speed*.28);
    return float3(d/max(.07,dist)*(.066*crest+.24*tail),tail+.31*max(0.,crest))*fade;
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
    float3 disturbance=wake(q,f.eyeTime.xz,f.localFlow)+wake(q,f.contact.xz,f.flow)*f.contact.w;
    offset+=disturbance.xy;
    float3 N=normalize(float3(offset.x,1,offset.y));
    float angle=saturate(dot(V,N));
    float fres=.09+.84*pow(1.-angle,3.04);
    float2 delta=offset*float2(.38,.62)*(.47+.53*rippled);
    float3 refl=reflectionMap.SampleLevel(clampSampler,uv+delta,0).rgb;
    float3 b=reflectionMap.SampleLevel(clampSampler,uv+delta*.81,0).rgb;
    refl=toDisplay(lerp(refl,b,.34));
    float shade=visibility(p,N);
    float crest=smoothstep(.59,.91,.43*waves.y+.57*swell.w);
    float3 deep=float3(.049,.17,.194);
    float3 shallows=float3(.088,.405,.403);
    float nearQuay=smoothstep(-22,-12,p.x)*(1-smoothstep(21,32,abs(p.z)));
    float3 water=lerp(deep,shallows,saturate(.3*waves.w+nearQuay*.53+.13*crest));
    water*=.58+.51*shade-.36*sheltered;
    water+=.45*lamps(p);
    float2 warped=uv+offset*(.035+.042*rippled);
    float d=bedDepth.SampleLevel(pointSampler,warped,0);
    if(d<i.h.z) {warped=uv;d=bedDepth.SampleLevel(pointSampler,uv,0);}
    float floorDistance=.045/(1.-d*(1.-.045/392.));
    float thickness=max(0.,floorDistance-rcp(i.h.w));
    float3 tint=exp(-float3(3.81,1.69,1.43)*thickness);
    float3 below=toDisplay(bedColor.SampleLevel(clampSampler,warped,0).rgb);
    water=lerp(water,below,tint);
    float3 color=lerp(water,refl,saturate(fres+.075));
    float shine=pow(saturate(dot(normalize(f.sun.xyz+V),N)),120);
    color+=light*shine*shade*.72+(.019+crest*.04)*small.r;
    float wetEdge=exp(-abs(p.x+15.)*2.41);
    float stairs=length(float2(max(0,abs(p.x-1.8)-1.87),abs(abs(p.z+2)-12+2.22*f.screen.z)));
    wetEdge+=exp(-5*stairs);
    float foam=smoothstep(.31,.76,.53*waves.b+.47*small.g);
    wetEdge+=.53*exp(-5.2*thickness);
    color=lerp(color,float3(.77,.838,.811),saturate((wetEdge*.72+disturbance.z*1.04)*foam));
    if(f.contact.w>.5 && abs(p.y-f.contact.y)<1) {
        float d=length(p.xz-f.contact.xz);
        color*=1-.54*exp(-4*d);
        color+=.067*smoothstep(.76,1,sin((d-time)*26))*exp(-.95*d);
    }
    return float4(toLinear(sceneTint(fogAt(p,color,dist),uv)),1);
}
