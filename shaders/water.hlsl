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
// A recall leaves the previous body position shortly before the waves
// relax. A low or dry origin cannot stamp a ripple into a different pool.
float3 departure(float2 q,float4 trace) {
    float age=trace.w;
    float gap=f.screen.z-trace.y;
    if(age>=1. || gap<.024 || gap>1.4)return 0;
    float2 delta=q-trace.xz;
    float radius=length(delta);
    float d=radius-(.29+1.58*age);
    float envelope=exp(-abs(d)*8.4)*(1.-age)*(1.-age);
    return float3(.15*delta/max(.001,radius)*cos(32*d),.36)*envelope;
}
// Low contrast refracted light nets on the concrete, locked to the
// submerged point rather than the camera. Neighbor cells move continuously.
float lattice(float2 p,float time) {
    float2 tile=floor(p),uv=frac(p);
    float2 best=2.;
    [unroll]for(int y=-1;y<=1;y++)[unroll]for(int x=-1;x<=1;x++) {
        float2 offset=float2(x,y);
        float4 seed=grain4(tile+offset);
        float2 d=offset+.5+.363*sin(6.283*seed.xy+time*(.56+.42*seed.zw))-uv;
        float h=dot(d,d);
        best=float2(min(h,best.x),min(best.y,max(h,best.x)));
    }
    float diff=(best.y-best.x)/max(.208,sqrt(best.y)+sqrt(best.x));
    return exp(-diff*24.);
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
    float3 disturbance=wake(q,f.localPosition.xz,f.localFlow)*f.localPosition.w+wake(q,f.contact.xz,f.flow)*f.contact.w;
    disturbance+=departure(q,f.echoA)+departure(q,f.echoB);
    offset+=disturbance.xy;
    // A broken cross sea beyond the dock becomes short capillary waves
    // under the span. Include the slope of the displaced water mesh.
    float2 gradient=.62*cos(dot(q,float2(.53,.83))+.95*time)*float2(.53,.83)
                    +.38*cos(dot(q,float2(-1.4,.41))-1.58*time)*float2(-1.4,.41);
    offset-=gradient*lerp(.017,.15,smoothstep(13.,47.,max(abs(q.x-2),abs(q.y+2))));
    offset+=(small.zy-.5)*.047*rippled*(1.-.61*sheltered);
    float2 windDir=float2(.8977,.44);
    float2 angled=float2(dot(q,windDir),dot(q,float2(-.44,.8977)));
    float4 chop=grain4(angled*float2(6.47,2.42)-float2(2.16,.39)*time+.25*swell.rb);
    offset+=((chop.xy-.5)*.107+windDir*sin(angled.x*43.-time*9.+waves.r*6.)*.023)
             *(.23+.77*rippled)*(1.-.67*sheltered);
    float3 N=normalize(float3(offset.x,1,offset.y));
    float angle=saturate(dot(V,N));
    float fres=.039+.91*pow(1.-angle,3.7);
    float2 delta=offset*float2(.38,.62)*(.47+.53*rippled);
    float3 refl=reflectionMap.SampleLevel(clampSampler,uv+delta,0).rgb;
    float3 b=reflectionMap.SampleLevel(clampSampler,uv+delta*.81,0).rgb;
    refl=toDisplay(lerp(refl,b,.34));
    float shade=visibility(p,N);
    float crest=smoothstep(.59,.91,.43*waves.y+.57*swell.w);
    float3 deep=float3(.036,.12,.145);
    float3 shallows=float3(.068,.278,.293);
    float nearQuay=smoothstep(-22,-12,p.x)*(1-smoothstep(21,32,abs(p.z)));
    float3 water=lerp(deep,shallows,saturate(.3*waves.w+nearQuay*.53+.13*crest));
    water*=.58+.51*shade-.36*sheltered;
    water+=.45*lamps(p);
    // Use the *unwarped* water/bed separation for contacts. A screen-space
    // refraction crossing a leg or rail must not create a bright foam patch.
    float unwarpedZ=bedDepth.Load(int3(i.h.xy,0));
    float gap=max(0.,.045/(1.-unwarpedZ*(1.-.045/392.))-rcp(i.h.w));
    float2 warped=uv+offset*(.038+.036*rippled)*saturate(gap*8.);
    float d=bedDepth.SampleLevel(pointSampler,warped,0);
    if(d<i.h.z) {warped=uv;d=unwarpedZ;}
    float floorDistance=.045/(1.-d*(1.-.045/392.));
    float thickness=max(0.,floorDistance-rcp(i.h.w));
    float3 tint=exp(-float3(2.02,.843,.697)*thickness);
    float3 below=toDisplay(bedColor.SampleLevel(clampSampler,warped,0).rgb);
    float3 bed=below;
    if(thickness<2.78 && dist<14. && sheltered<.86) {
        float4 world=mul(f.invViewProj,float4(warped*2.-1.,d,1.));
        float3 floor=world.xyz/max(.0001,world.w);
        float bottom=smoothstep(.11,.38,p.y-floor.y)*(1.-smoothstep(1.3,2.74,thickness));
        float2 u=floor.xz+float2(.39,-.346)*(p.y-floor.y);
        float2 slip=grain4(u*4.76+.32*waves.rg+time*float2(.811,.63)).rg;
        float caustic=lattice(u*2.11+.227*waves.rb+.43*swell.gb+.149*slip,time);
        float ratio=caustic*bottom*(.23+.77*shade)*smoothstep(.276,.805,swell.b*.62+waves.b*.38)*(1.-sheltered)*(1.-smoothstep(6.,14.,dist));
        water+=float3(.068,.129,.111)*bottom*(.36+.64*swell.b);
        bed+=float3(.97,.783,.358)*ratio*(.534+.29*chop.w);
    }
    water=lerp(water,bed,tint);
    float contact=saturate(1.-gap*4.7);
    float3 color=lerp(water,refl,saturate(fres+.111-.103*contact));
    float shine=pow(saturate(dot(normalize(f.sun.xyz+V),N)),134);
    float scatter=pow(saturate(.68*small.g+.32*chop.w),9.);
    float sparks=length(drops)*rippled;
    color+=light*shine*shade*.63+(.009+crest*.021)*small.r;
    color+=float3(.46,.58,.63)*(.46*scatter+1.69*sparks)*(.16+.84*(1.-sheltered));
    // Break foam against real walls, grazing steps and swimmers. Coarse
    // masses turn into individual bubbles near the camera, with dark gaps.
    float2 wash=.26*swell.rg+float2(.63,-.24)*time;
    float4 cells=grain4(q*float2(31.,35.)+wash*2.8+waves.rg*.7);
    float eddy=.35*waves.b+.28*small.g+.18*small.b+.19*cells.r;
    float bubbles=smoothstep(.43,.69,eddy)*(.25+.75*smoothstep(.29,.83,cells.b));
    float surge=exp(-13.*gap)*(.32+.62*crest)+.32*contact*waves.y;
    float caps=pow(saturate(crest*1.22-.23),4)*smoothstep(21,43,dist);
    float trail=disturbance.z*smoothstep(.008,.215,gap);
    float foam=saturate(surge*.51+trail*.94+caps*.9)*bubbles;
    color*=1.-.16*exp(-gap*13.);
    color=lerp(color,lerp(float3(.35,.44,.405),float3(.732,.812,.75),shade),foam);
    if(f.contact.w>.5 && abs(p.y-f.contact.y)<1) {
        float r=length(p.xz-f.contact.xz);
        color*=1-.37*exp(-3.5*r);
    }
    return float4(toLinear(sceneTint(fogAt(p,color,dist),uv)),1);
}
