#include "common.hlsli"

struct Water {float4 h:SV_Position;float3 p:TEXCOORD0;};
Water waterVS(uint vertex:SV_VertexID) {
    const float2 corner[6]={float2(-1,-1),float2(1,-1),float2(1,1),
                            float2(-1,-1),float2(1,1),float2(-1,1)};
    uint index=vertex/6;
    float2 cell=float2(index%160,index/160)+(corner[vertex%6]+1)*.5;
    float2 t=(cell-80.)/80.;
    float2 p=t*(27.+165.*t*t);
    if(f.field.w>.5)p=f.eyeTime.xz+t*(39.+2250.*t*t*t*t);
    float exposed=smoothstep(10.,37.,max(abs(p.x-2),abs(p.y+2)));
    float energy=lerp(.029,.374,exposed)*(1.-.47*indoor(float3(p.x,f.screen.z,p.y)));
    if(f.field.w>.5)energy*=lerp(.194,1.,smoothstep(169.,320.,length(p*float2(1.28,1.))));
    float crest=sin(dot(p,float2(.53,.83))+.95*f.eyeTime.w)*.62+
                sin(dot(p,float2(-1.4,.41))-1.58*f.eyeTime.w)*.38;
    Water o;
    o.p=float3(p.x,f.screen.z+crest*energy,p.y);
    o.h=mul(f.viewProj,float4(o.p,1));
    return o;
}
// Jitter the centre, size, lifetime and strength on every strike. Keep
// both rings inside the footprint so a ripple never ends on a tile edge.
float3 impact(float2 where,float time) {
    float2 cell=floor(where);
    float4 seed=grain4(cell);
    float cycle=time*(1.21+.84*seed.w)+seed.z;
    float4 storm=grain4(cell+floor(cycle)*float2(59,17));
    float2 d=frac(where)-lerp(.307,.693,storm.xy);
    float age=frac(cycle);
    float r=length(d);
    float phase=r-(.16+.151*storm.w)*sqrt(age);
    float amp=smoothstep(.22,.91,storm.z)*(1.-smoothstep(.04,.74,age));
    float pulse=sin(phase*185.)*exp(-47.*abs(phase));
    float bead=exp(-41.*r-21.*age);
    return float3(d*(pulse/max(.05,r)),bead+.078*abs(pulse))*amp;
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
// The case drops through the water in two stages. The wake outlives
// the visible handle. Skip both the trigonometry and foam on dry decks.
float3 drawdown(float2 q,float4 lift,float jitter) {
    float age=lift.w;
    if(age<=0. || age>=1.)return 0;
    float2 delta=q-lift.xz;
    if(dot(delta,delta)>4.8)return 0;
    float r=length(delta);
    float d=r-.329-age*1.54+.053*jitter;
    float lead=exp(-9.4*abs(d))*cos(31.*d);
    float boil=exp(-5.1*abs(d+.245))*smoothstep(.065,.19,age);
    float wet=smoothstep(.056,.395,f.screen.z-lift.y)*smoothstep(.0,.109,age)*(1.-smoothstep(.19,.98,age));
    return float3((.196*lead-.082*boil)*delta/max(.015,r),.64*boil+.35*max(0.,lead))*wet;
}
// The refracted footprint contracts along the direction of each wave.
// A nearly singular area transform forms a bright caustic. Two crossed
// bands of moving waves produce curved folds, without a repeating cell.
float focusNet(float2 p,float time,float depth) {
    float4 ax=float4(.95,.40,-.71,.16),az=float4(.31,.917,.704,-.987);
    float4 bx=float4(.77,-.88,.58,-.26),bz=float4(-.638,-.475,.815,.966);
    float4 longWave=(ax*p.x+az*p.y)*float4(11.4,14.9,8.2,17.1)+
                    float4(-1.49,1.88,1.48,-2.34)*time;
    float4 shortWave=(bx*p.x+bz*p.y)*float4(24.5,19.8,32.4,27.2)+
                     float4(-2.86,2.45,-3.27,-3.14)*time;
    float4 a=cos(longWave)*float4(.57,.47,.43,.35);
    float4 b=cos(shortWave)*float4(.199,.24,.133,.22);
    float fall=saturate(depth*1.79);
    float xx=1.-fall*(dot(ax*ax,a)+dot(bx*bx,b));
    float zz=1.-fall*(dot(az*az,a)+dot(bz*bz,b));
    float xz=fall*(dot(ax*az,a)+dot(bx*bz,b));
    float area=abs(xx*zz-xz*xz);
    return .066/(.066+17.*area*area)+.13*exp(-4.12*area);
}

float shoreDistance(float2 q) {
    // Waterline in src/client/waterline.hpp supplies one texel per
    // 6.25 cm and ten distance units per texel. Fade outside the survey.
    float4 shore=shoreline.SampleLevel(clampSampler,q/64.+.5,0);
    float y=f.screen.z;
    float gap=lerp(shore.x,shore.y,smoothstep(-.244,.067,y));
    gap=lerp(gap,shore.z,smoothstep(.067,.397,y));
    gap=lerp(gap,shore.w,smoothstep(.397,.743,y));
    return 1.59375*lerp(gap,1.,smoothstep(29.,31.9,max(abs(q.x),abs(q.y))));
}
// Join each ankle to its own side of the pelvis as the tide rises.
// Skinned foot positions keep this leading edge on the animated legs.
float legWash(float2 q,float4 body,float4 flow,float4 foot,float2 side) {
    float depth=f.screen.z-foot.y;
    float h=saturate(depth*1.2);
    float2 d=q-lerp(foot.xz,body.xz+side*.119,h*.82);
    float r=length(d);
    float boundary=abs(r-(foot.w+.048*h));
    float moving=saturate(length(flow.xy)*.307);
    float strength=smoothstep(.014,.213,depth)*body.w*step(.001,foot.w);
    return strength*(.45+.99*moving)*exp(-max(0.,boundary-.044)*(17.-8.*moving));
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
    float3 drops=impact(q*2.44,time)+impact(float2(q.x-q.y,q.x+q.y)*3.25+7.65,time*1.26);
    float2 offset=(swell.rg-.5)*.081+(waves.rg-.5)*.106+((small.rg-.5)*.041+drops.xy*.124)*rippled;
    float sheltered=indoor(p);
    float exposed=smoothstep(10.,37.,max(abs(q.x-2),abs(q.y+2)));
    offset*=1-.62*sheltered;
    float3 disturbance=wake(q,f.localPosition.xz,f.localFlow)*f.localPosition.w+wake(q,f.contact.xz,f.flow)*f.contact.w;
    disturbance+=departure(q,f.echoA)+departure(q,f.echoB);
    disturbance+=drawdown(q,f.wells[0],waves.g)+drawdown(q,f.wells[1],waves.g);
    offset+=disturbance.xy;
    // A broken cross sea beyond the dock becomes short capillary waves
    // under the span. Include the slope of the displaced water mesh.
    float2 gradient=.62*cos(dot(q,float2(.53,.83))+.95*time)*float2(.53,.83)
                    +.38*cos(dot(q,float2(-1.4,.41))-1.58*time)*float2(-1.4,.41);
    offset-=gradient*lerp(.029,.374,exposed)*(1.-.47*sheltered);
    offset+=(small.zy-.5)*.047*rippled*(1.-.61*sheltered);
    float2 windDir=float2(.8977,.44);
    float2 angled=float2(dot(q,windDir),dot(q,float2(-.44,.8977)));
    float4 chop=grain4(angled*float2(6.47,2.42)-float2(2.16,.39)*time+.25*swell.rb);
    offset+=((chop.xy-.5)*.107+windDir*sin(angled.x*43.-time*9.+waves.r*6.)*.023)
             *(.33+.81*rippled+.53*exposed)*(1.-.53*sheltered);
    float3 N=normalize(float3(offset.x,1,offset.y));
    float angle=saturate(dot(V,N));
    float fres=.039+.91*pow(1.-angle,3.7);
    // Large, grazing waves break up the far reflection. Limit the
    // distortion in the foreground to keep nearby silhouettes readable.
    float2 delta=offset*float2(.3,.524)*(.53+.47*rippled);
    // Strong cross-seas should still reflect a nearby part of the sky.
    // Keep the limit inside the sampling guard in tideRows().
    delta.y=clamp(delta.y,-.22,.22);
    float3 refl=mirrored(uv+delta,false);
    float3 b=mirrored(uv+delta*.81,false);
    refl=toDisplay(lerp(refl,b,.34));
    float shade=visibility(p,N);
    float crest=smoothstep(.59,.91,.43*waves.y+.57*swell.w);
    float3 deep=float3(.043,.116,.137);
    float3 shallows=float3(.064,.263,.278);
    float nearQuay=smoothstep(-22,-12,p.x)*(1-smoothstep(21,32,abs(p.z)));
    float3 water=lerp(deep,shallows,saturate(.261*waves.w+nearQuay*.53+.156*crest));
    water*=.635+.51*shade-.27*sheltered;
    water=toDisplay(toLinear(water)+lamps(p,N,V,float3(.049,.148,.135),.214));
    // Use the *unwarped* water/bed separation for contacts. A screen-space
    // refraction crossing a leg or rail must not create a bright foam patch.
    float unwarpedZ=bedDepth.Load(int3(i.h.xy,0));
    float gap=max(0.,linearDepth(unwarpedZ)-rcp(i.h.w));
    float2 warped=uv+offset*(.038+.036*rippled)*saturate(gap*8.);
    float d=bedDepth.SampleLevel(pointSampler,warped,0);
    if(d<i.h.z) {warped=uv;d=unwarpedZ;}
    float floorDistance=linearDepth(d);
    float thickness=max(0.,floorDistance-rcp(i.h.w));
    float3 tint=exp(-float3(2.02,.843,.697)*thickness);
    float3 below=toDisplay(bedColor.SampleLevel(clampSampler,warped,0).rgb);
    float3 bed=below;
    if(thickness<2.78 && dist<14. && sheltered<.86) {
        float4 world=mul(f.invViewProj,float4(warped*2.-1.,d,1.));
        float3 floor=world.xyz/max(.0001,world.w);
        float bottom=smoothstep(.11,.38,p.y-floor.y)*(1.-smoothstep(1.3,2.74,thickness));
        float2 u=floor.xz+float2(.39,-.346)*(p.y-floor.y);
        float2 slip=grain4(u*2.57+.17*waves.rg+time*float2(.27,.33)).rg;
        float2 ray=u+.052*waves.rb+.146*swell.rg+.072*slip;
        float caustic=focusNet(ray,time,p.y-floor.y);
        float4 cloud=grain4(u*.395+time*float2(.104,-.044));
        float pool=smoothstep(.346,.808,.69*cloud.g+.215*swell.b+.095*waves.z);
        // Large cloud banks broaden the light source. Only the narrow
        // breaks in cloud keep a concentrated fold on the flooded slab.
        float beam=pool*pool*(.32+.68*cloud.b);
        float ratio=bottom*(.089+.911*shade)*(1.-sheltered)*(1.-smoothstep(6.,14.,dist));
        float spread=lerp(.48*sqrt(caustic),caustic,beam);
        water+=float3(.054,.153,.121)*bottom*(.227+.58*pool);
        bed+=float3(.853,.973,.776)*ratio*(.031*pool+(.104*pool+.376*beam)*spread);
    }
    water=lerp(water,bed,tint);
    float contact=saturate(1.-gap*4.7);
    // Wave energy against the same submerged edge from every angle.
    float edgeDistance=shoreDistance(q);
    // Reconstruct vertical separation from unwarped linear depth. At the
    // first few millimetres of flooding the slab still shows through the
    // wetting front. A piling or an ankle can make foam at the same depth.
    float film=gap*abs(f.eyeTime.y-p.y)*i.h.w;
    float upright=1.-smoothstep(.036,.216,edgeDistance);
    float wetEdge=smoothstep(.0004,.021+.007*small.g+.019*swell.g,film);
    float sideWash=max(upright,smoothstep(.033,.142,film));
    float3 color=lerp(water,refl,saturate(fres+.131-.117*contact));
    float shine=pow(saturate(dot(normalize(f.sun.xyz+V),N)),134);
    float scatter=pow(saturate(.68*small.g+.32*chop.w),9.);
    float sparks=(drops.z+.143*length(drops.xy))*rippled;
    color+=light*shine*shade*.63+(.009+crest*.021)*small.r;
    color+=float3(.53,.67,.76)*(.54*scatter+1.46*sparks)*(1.-.975*sheltered);
    float2 wash=.26*swell.rg+float2(.63,-.24)*time;
    float4 cells=grain4(q*float2(33.,39.)+wash*2.8+waves.rg*.7);
    float4 flecks=grain4(q*float2(73.,85.)+wash*5.4+chop.rg);
    float eddy=.39*waves.b+.28*small.g+.18*small.b+.15*cells.r;
    float froth=.44*smoothstep(.257,.69,eddy)+.56*smoothstep(.46,.734,eddy);
    float airy=lerp(.65,.13,rippled)+rippled*(.41*cells.b+.54*smoothstep(.26,.76,flecks.b));
    float bubbles=froth*airy;
    float swellHeight=.55*swell.w+.32*waves.r+.13*chop.g;
    float surge=exp(-edgeDistance*(13.1-9.4*swellHeight));
    float breaker=surge*smoothstep(.194,.67,swellHeight)*(.83+1.42*crest)*(1.-.59*sheltered);
    // Stretch broken whitecaps along the travelling crests, breaking
    // them on the cross swell. A wind-torn streak survives at a distance.
    float along=dot(q,float2(.53,.83))+.95*time;
    float across=dot(q,float2(-.83,.53));
    float4 bank=grain4(float2(along*.69,across*.202)-time*float2(.02,.089));
    float crossSea=sin(dot(q,float2(-1.4,.41))-1.58*time);
    float front=along+.281*crossSea+.74*(bank.b-.5)+.17*(swell.r-.5);
    float lip=saturate(1.-abs(cos(front))*(3.65-1.98*bank.y))*smoothstep(.52,.92,sin(front));
    float wind=smoothstep(.291,.72,.654*bank.r+.322*swell.g+.134*crossSea);
    float caps=exposed*(1.29*lip*wind+.17*pow(saturate(crest*1.26-.23),4));
    // Small bright raindrop crowns sit on the surface. Roof run-off
    // gathers along the two shelter lips and the landing above the channel.
    float beam=abs(q.y+2.);
    float seam=abs(beam-4.15);
    float drain=max(exp(-seam*18.)*(1.-smoothstep(12.4,13.4,abs(q.x-2.))),
                    exp(-abs(beam-18.04)*22.)*(1.-smoothstep(7.5,8.9,abs(q.x-.44))));
    float crown=pow(saturate(.57*cells.r+.43*flecks.r),18.);
    color+=float3(.8,.91,.96)*crown*(2.68*drain+.89-.81*sheltered)*(.46+.54*rippled);
    float legs=0;
    if(length(q-f.contact.xz)<1.36 && f.contact.w>.5) {
        legs=legWash(q,f.contact,f.flow,f.soles[0],-f.footAxis.xy)+
             legWash(q,f.contact,f.flow,f.soles[1], f.footAxis.xy);
    }
    if(length(q-f.localPosition.xz)<1.36 && f.localPosition.w>.5) {
        legs+=legWash(q,f.localPosition,f.localFlow,f.soles[2],-f.footAxis.zw)+
              legWash(q,f.localPosition,f.localFlow,f.soles[3], f.footAxis.zw);
    }
    float agitation=1.43*breaker+.24*contact*sideWash+1.29*disturbance.z+legs+caps+.37*drain;
    // The thin wet edge clings to a solid surface. Outside that film
    // broken strands of foam stretch across the wake and dissolve in eddies.
    float edge=exp(-gap*28.)*smoothstep(.22,.71,.54*cells.g+.46*flecks.a);
    float lace=1.-smoothstep(.033,.165,abs(.296*waves.b+.41*cells.r+.294*flecks.a-.538));
    float breakerFilm=(.68*breaker+.49*legs+.38*disturbance.z)*lace;
    float foam=saturate(agitation*(bubbles*1.08+.066*cells.a)+.43*edge*sideWash+.595*breakerFilm);
    color*=1.-.16*exp(-gap*13.)-.19*surge;
    float3 foamColor=lerp(float3(.38,.498,.507),float3(.791,.839,.823),shade*.83+.17);
    color=lerp(color,foamColor*(1.-.33*sheltered),foam);
    if(f.contact.w>.5 && abs(p.y-f.contact.y)<1) {
        float r=length(p.xz-f.contact.xz);
        color*=1-.37*exp(-3.5*r)*(1.-.81*foam);
    }
    if(f.field.w>.5) {
        // On long views, fade out high frequency foam and reflection detail.
        float haze=smoothstep(75.,466.,dist);
        float3 offshore=float3(.055,.217,.242)*(.831+.329*grain4(p.xz*.009).g);
        offshore+=float3(.16,.19,.23)*fres;
        color=lerp(color,offshore,haze*.86);
    }
    float3 shaded=toLinear(sceneTint(fogAt(p,color,dist),uv));
    // The captured opaque pass has already received fog and exposure.
    // Return exactly that sample where the film meets the solid, including
    // the straight segments of the displaced water grid.
    [branch]if(wetEdge<1.) {
        float3 dry=bedColor.Load(int3(i.h.xy,0)).rgb;
        shaded=lerp(dry,shaded,max(wetEdge,.91*upright));
    }
    return float4(shaded,1);
}
