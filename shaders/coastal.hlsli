#include "sea.hlsli"

// The hull, feet and splashes use the same contact data in both waters.
float3 disturbanceAt(float2 q,float wave) {
    float3 result=waterWake(q,f.localPosition.xz,f.localFlow,f.screen.z)*f.localPosition.w+
                  waterWake(q,f.contact.xz,f.flow,f.screen.z)*f.contact.w;
    result+=departure(q,f.echoA)+departure(q,f.echoB);
    result+=drawdown(q,f.wells[0],wave)+drawdown(q,f.wells[1],wave);
    return result;
}
float legFoam(float2 q) {
    float legs=0.;
    if(length(q-f.contact.xz)<1.36 && f.contact.w>.5) {
        legs=legWash(q,f.contact,f.flow,f.soles[0],-f.footAxis.xy)+
             legWash(q,f.contact,f.flow,f.soles[1], f.footAxis.xy);
    }
    if(length(q-f.localPosition.xz)<1.36 && f.localPosition.w>.5) {
        legs+=legWash(q,f.localPosition,f.localFlow,f.soles[2],-f.footAxis.zw)+
              legWash(q,f.localPosition,f.localFlow,f.soles[3], f.footAxis.zw);
    }
    return legs;
}

float3 islandSurface(Water i) {
    float3 p=i.p,delta=f.eyeTime.xyz-p;
    float dist=length(delta),time=f.eyeTime.w;
    float3 V=delta/max(.01,dist);
    float z=rcp(i.h.w);
    float2 q=p.xz,uv=i.h.xy/f.screen.xy;
    float4 bed=shoal(q);
    SeaState sea=seaAt(q,bed);
    float open=sea.offshore;
    float footprint=max(length(ddx(q)),length(ddy(q)));
    float ripple=1.-smoothstep(.045,.277,footprint);
    float fine=1.-smoothstep(.009,.071,footprint);
    float coarse=1.-smoothstep(.24,1.71,footprint);
    // The current follows the winding channel through the forest.
    // Wind ripples ride across it and gather in streaks on open water.
    float channel=34.*sin(.0156*q.y)+21.*sin(.032*q.y)+6.*sin(.067*q.y)+4.;
    float2 drift=float2(q.y, .826*(q.x-channel));
    float2 slant=float2(.84*q.x-.543*q.y,.543*q.x+.84*q.y);
    float4 broad=grain4(drift*float2(.661,1.42)-time*float2(.51,.022));
    float4 swell=grain4(slant*float2(.849,.532)-time*float2(1.412,.039));
    float4 mass=lerp(broad,swell,open);
    float4 waves=grain4(slant*float2(3.19,2.17)-float2(1.82,-.17)*time+.59*mass.rg);
    float4 current=grain4(drift*float2(2.97,4.97)-float2(1.65,.008)*time+1.14*broad.rg);
    float4 chop=lerp(current,waves,.34+.66*open);
    float4 small=grain4(slant*float2(10.91,6.7)-time*float2(3.28,.367)+.626*chop.gb);
    float4 speck=grain4(slant*float2(28.7,21.5)-time*float2(4.51,-.38)+chop.zw);
    float3 drops=impact(q*2.44,time)+impact(float2(q.x-q.y,q.x+q.y)*3.25+7.65,time*1.26);
    drops*=fine*f.sun.w;
    float3 wake=disturbanceAt(q,chop.g);
    float2 slope=sea.slope;
    [branch]if(sea.beach>.001) {
        // Near a headland turn the wave normal toward rising ground.
        float2 grad=float2(shoal(q+float2(1.46,0)).a-shoal(q-float2(1.46,0)).a,
                           shoal(q+float2(0,1.46)).a-shoal(q-float2(0,1.46)).a);
        slope+=grad*rsqrt(.001+dot(grad,grad))*.169*sea.beach*(cos(sea.front)+.508*cos(2.*sea.front-.68));
    }
    float3 shortWaves=band(q,time,float4(2.732,2.164,4.623,-2.139),float4(.709,-2.24,-.783,-5.12),
                           float4(5.263,5.527,6.781,7.376),float4(.0189,.0161,.0107,.00856));
    slope+=shortWaves.yz*(.144+.956*open)*coarse;
    float2 detail=(mass.rg-.5)*.076+(chop.rg-.5)*.132;
    detail+=ripple*((small.ag-.5)*.116+(waves.ar-.5)*.055)+fine*(speck.ba-.5)*.073;
    detail*=.921+.713*open+.624*sea.beach;
    float2 offset=-slope*(.37+.63*coarse)+detail*(.21+.79*coarse);
    offset+=wake.xy+.139*drops.xy;
    float3 N=normalize(float3(offset.x,1.,offset.y));
    float3 R=reflect(-V,N);
    float face=saturate(dot(N,V));
    float fresnel=.02036+.97964*pow(1.-face,5.);
    float shadow=visibility(p,N);
    // A flat normal projects to the original screen position. Bend the
    // reflected ray in world space so a camera turn cannot rotate ripples.
    float reach=lerp(.587,.782,open)*clamp(dist,1.83,24.);
    float4 reflected=mul(f.mirrorProj,float4(p+reach*R,1.));
    float2 duv=.5+.5*reflected.xy/max(.001,reflected.w)-uv;
    duv=clamp(duv,float2(-.169,-.218),float2(.169,.218));
    float2 sampleUV=uv+duv;
    float2 room=smoothstep(.0,.068,min(sampleUV,1.-sampleUV));
    float3 sky=lerp(float3(.193,.271,.314),radiance(R),smoothstep(.04,.31,R.y));
    float3 mirror=lerp(lerp(mirrored(uv,false),sky,open*.86),mirrored(sampleUV,false),room.x*room.y);
    mirror=lerp(mirror,sky,.45*open*smoothstep(36.,146.,dist));
    // Refract into the saved scene. Reject a jump through a foreground
    // silhouette. Use vertical gap for shoreline wetting, and optical
    // path length along the refracted ray for absorption.
    float gap=max(0.,linearDepth(bedDepth.Load(int3(i.h.xy,0)))-z);
    float film=gap*abs(delta.y)*i.h.w;
    float3 T=refract(-V,N,.7502);
    float path=min(3.14,min(film+.158,max(.0,sea.depth+.211))/max(.33,-T.y));
    float4 hit=mul(f.viewProj,float4(p+T*path,1.));
    float2 aimed=.5+.5*hit.xy/max(.001,hit.w);
    float2 read=lerp(uv,aimed,.741*smoothstep(.018,.269,gap));
    float d=bedDepth.SampleLevel(pointSampler,read,0);
    float behind=linearDepth(d)-z;
    if(d<=i.h.z||any(read<0.)||any(read>1.)||abs(gap-behind)>.62+.71*gap) {
        read=uv;behind=gap;
    }
    float thickness=max(0.,min(behind,lerp(path,behind,.277)));
    float3 floor=bedColor.SampleLevel(clampSampler,read,0).rgb;
    float3 absorption=exp(-float3(1.76,.739,.631)*thickness);
    float dim=.61+.39*shadow;
    float shallow=1.-smoothstep(.21,2.13,sea.depth);
    float3 deep=lerp(float3(.006,.042,.045),float3(.0036,.04,.053),open);
    float3 scattering=lerp(deep,float3(.021,.082,.074),shallow)*dim*(.856+.293*mass.b);
    [branch]if(dist<16.&&thickness<2.86) {
        float2 focus=p.xz+T.xz*path+.096*waves.rg+.138*mass.rg;
        float caustic=focusNet(focus,time,path);
        float strength=shadow*smoothstep(.029,.274,film)*(1.-smoothstep(5.6,16.,dist));
        floor*=1.+strength*(.33+1.32*caustic)*(.43+.92*chop.z);
    }
    float3 body=lerp(scattering,floor,absorption);
    float translucence=saturate(.391+2.82*(p.y-f.screen.z));
    body+=float3(.004,.032,.024)*open*translucence*saturate(-dot(V.xz,f.sun.xz)+.27);
    // Cool transmitted light on the back of a crest, under the lip.
    float rim=open*smoothstep(.082,.421,sea.height)*saturate(1.17-.91*face);
    body+=float3(.005,.071,.047)*rim*(.49+.51*mass.x);
    float3 color=lerp(body,mirror,saturate(.041+.903*fresnel));
    float glint=saturate(dot(f.sun.xyz,R));
    float pin=(pow(glint,149.)*.374+pow(glint,973.)*.95);
    float scintillation=pow(saturate(.63*small.b+.49*speck.g-.171),14.);
    color+=light*shadow*pin*(.56+.44*ripple);
    color+=float3(.559,.701,.758)*(.381*scintillation*fine+1.25*drops.z);

    // Foam appears at a steep crest, or where a shore break runs out of
    // water. A lower, longer-lived wash lingers in its wake. All three
    // break into bubbles at the same scale as a wading hunter.
    float height=p.y-f.screen.z;
    float crest=smoothstep(.129,.437,max(height,sea.height)+.066*(waves.a-.5));
    float curl=dot(slope,float2(-.84,.543));
    float whitecap=open*crest*smoothstep(.019,.228,curl+.092*chop.r+.115*mass.a);
    whitecap*=.718+.46*mass.b;
    float feather=.272*swell.r+.29*mass.g+.291*chop.r+.147*waves.a;
    float breaking=.73*sin(sea.front)+.27*sin(2.*sea.front-.68);
    float surge=sea.beach*smoothstep(.016,.939,breaking+.38*(mass.a-.475)+.73*height);
    float backwash=sea.beach*exp(-abs(sea.depth-.39)*1.52)*smoothstep(.231,.871,.53-.48*cos(sea.front));
    // The sight ray can jump several metres at the edge of a
    // submerged boulder. Only the local depth can drive the backwash.
    float wetDepth=max(0.,sea.depth+height);
    float wash=open*(1.-smoothstep(.088,.723,wetDepth))*(.172+.491*surge+.492*backwash);
    float edge=1.-smoothstep(.018,.154,min(wetDepth,gap));
    float4 froth=grain4(13.24*q+2.124*mass.ba+small.rg-float2(1.71,.811)*time);
    float4 bead=grain4(51.3*q+froth.rg+chop.ba-float2(2.23,1.45)*time);
    float eddy=.34*mass.g+.29*chop.a+.21*froth.g+.16*small.r;
    float lace=1.-smoothstep(.024,.148,abs(.314*small.g+.379*froth.a+.307*bead.b-.513));
    float bubbles=lerp(.54,smoothstep(.293,.807,.439*froth.g+.296*bead.a+.265*lace),fine);
    float4 swirl=grain4(slant*float2(1.45,2.65)-time*float2(.63,-.22)+.612*mass.rg);
    float hollows=.415*swirl.b+.266*mass.a+.198*chop.b+.121*small.r;
    float holes=smoothstep(.257,.571,hollows+.118*lace);
    float vein=1.-smoothstep(.012,.082,abs(hollows-.362));
    float surface=1.129*whitecap+.69*surge+.219*backwash+.463*wash+(.026+.109*open)*edge;
    surface*=.46+.77*feather;
    float seaFoam=smoothstep(.467,1.118,.728*surface+.762*eddy);
    seaFoam*=smoothstep(.018,.281,surface)*(.19+.66*holes+.241*vein);
    float contact=legFoam(q)+wake.z*1.13;
    float foam=saturate((seaFoam*(.326+.79*bubbles)+.21*lace*wash+(.03+.167*open)*edge*lace)*coarse+
                         (.44+.76*bubbles)*contact+.217*drops.z);
    float windward=.79*whitecap*smoothstep(.17,.76,feather+.123*mass.a);
    foam=saturate(foam+windward*lerp(.41,.092,coarse));
    float3 air=lerp(float3(.187,.239,.257),float3(.731,.811,.818),.66*shadow+.34*eddy);
    color=lerp(color,air,foam);
    if(f.contact.w>.5 && abs(p.y-f.contact.y)<1) {
        color*=1.-.37*exp(-3.5*length(q-f.contact.xz))*(1.-.81*foam);
    }
    float3 result=toLinear(sceneTint(fogAt(p,toDisplay(color),dist),uv));
    float wet=smoothstep(.0013,.049+.043*speck.g,film);
    return lerp(bedColor.Load(int3(i.h.xy,0)).rgb,result,wet);
}
