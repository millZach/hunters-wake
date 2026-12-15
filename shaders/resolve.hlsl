#include "common.hlsli"
[[vk::binding(8,0)]] Texture2D<float4> sceneColor;
[[vk::binding(9,0)]] Texture2D<float> sceneDepth;
[[vk::binding(15,0)]] Texture2D<float4> previousColor;
[[vk::binding(16,0)]] Texture2D<float4> stableColor;

float4 resolveVS(uint id:SV_VertexID):SV_Position {
    return float4(float2((id<<1)&2,id&2)*2-1,0,1);
}
float3 displayCurve(float3 light) {
    // Linear-light floating point until the SDR display transform. Preserve
    // contrast below middle grey and roll bright lamps into the shoulder.
    float peak=max(.001,max(light.r,max(light.g,light.b)));
    float mapped=peak<.51?peak:.51+.49*(1.-exp(-2.04*(peak-.51)));
    return toDisplay(light*(mapped/peak));
}
float3 sampleColor(float2 uv) {
    return displayCurve(stableColor.SampleLevel(clampSampler,uv,0).rgb);
}
float luma(float3 c) {return dot(c,float3(.249,.666,.085));}
float depthAt(float2 uv) {
    float d=sceneDepth.SampleLevel(pointSampler,uv,0);
    return linearDepth(d);
}
// Surface diffusion in metres, on human skin only. Longer paths in the
// red channel soften the shadow side of a cheek. Preserve the unfiltered
// wet highlights and reject taps on lashes, eyes, hair or opaque cloth.
float3 skinScatter(float4 source,float2 uv,float z) {
    float radius=.0027*f.lens.z/z;
    if(radius<.51)return source.rgb;
    radius=min(radius,18.);
    float3 sum=source.rgb;
    float3 weight=1.;
    float2 sampleDir=float2(.651,.759);
    [unroll]for(int j=0;j<12;++j) {
        float r=(j+.73)/12.;
        float2 q=uv+sampleDir*(radius*r)/f.screen.xy;
        float4 p=sceneColor.SampleLevel(clampSampler,q,0);
        float localDepth=depthAt(q);
        float skin=saturate(2.*(p.a-1.36));
        skin*=1.-smoothstep(.0028,.0094,abs(z-localDepth));
        float3 w=skin*exp(-float3(2.52,6.1,11.9)*r*r);
        float3 clipped=min(p.rgb,source.rgb*2.7+.026);
        sum+=clipped*w;
        weight+=w;
        sampleDir=mul(float2x2(-.7373689,-.6754903,.6754903,-.7373689),sampleDir);
    }
    float3 diffuse=sum/weight;
    float preserve=smoothstep(.063,.21,luma(source.rgb-diffuse));
    float mix=smoothstep(.51,2.74,radius)*(1.-preserve);
    return lerp(source.rgb,diffuse,float3(.61,.46,.34)*mix);
}
// Estimate the solid angle subtended by nearby surfaces. Opposing
// horizons cancel on a flat plane. Reject silhouettes beyond a local
// distance, even when a distant wall projects right next to an arm.
float horizonPair(float2 uv,float2 pixel,float z,float metres,float2 offset,float span) {
    float2 tap=round(offset);
    float2 p=pixel*tap;
    float2 dz=z-float2(depthAt(uv+p),depthAt(uv-p));
    float halfSize2=dot(tap,tap)*metres*metres;
    float2 distance2=halfSize2+dz*dz;
    float2 elevation=dz*rsqrt(max(1.e-10,distance2));
    float2 range=1.-smoothstep(span*.38,span,abs(dz));
    float obscurance=saturate(elevation.x+elevation.y-.093);
    // Do not let the missing member of a pair turn an inclined plane
    // into a long dark fringe where it meets the sky.
    return obscurance*(elevation.x>elevation.y?range.x:range.y);
}
float contactShade(float2 uv,float2 pixel,float z) {
    if(z>40.)return 1.;
    float metres=z/f.lens.z;
    // Interleave the directions of the spiral over pixels and the four
    // subpixel positions. Resolve them with the rest of the HDR image.
    float2 q=floor(uv*f.screen.xy);
    float interleave=frac(52.982*frac(dot(q,float2(.06711056,.00583715))));
    float phi=3.14159265*frac(interleave+.375*f.temporal.w);
    float2 direction=float2(cos(phi),sin(phi));
    float phase=frac(dot(q,float2(.381966,.754878))+.25*f.temporal.w);
    float coverage=0.;
    [unroll]for(int k=0;k<7;k++) {
        float t=(k+phase)/7.;
        float radius=clamp((.012+.198*t*t)/metres,1.12,27.);
        coverage+=horizonPair(uv,pixel,z,metres,direction*radius,.31);
        direction=mul(float2x2(.362375,-.932032,.932032,.362375),direction);
    }
    float shade=coverage*.079;
    // At ground level an overhanging bank affects a larger solid angle
    // than a leaf or pebble. Keep this radius clear of the station lens.
    float exterior=f.field.w*smoothstep(38.,61.,max(abs(f.eyeTime.x),abs(f.eyeTime.z)));
    if(exterior>.001 && z>1.48) {
        float bank=0.;
        [unroll]for(int k=0;k<4;k++) {
            float radius=clamp((.217+.123*(k+phase))/metres,1.5,43.);
            bank+=horizonPair(uv,pixel,z,metres,direction*radius,1.017);
            direction=mul(float2x2(.707107,-.707107,.707107,.707107),direction);
        }
        shade+=.049*bank*exterior*smoothstep(1.48,4.31,z);
    }
    // At arm's length sample the contact between scales, lashes and fibres.
    [branch]if(metres<.0044) {
        float small=0.;
        [unroll]for(int j=0;j<4;j++) {
            float radius=clamp((.0024+(j+phase)*.0023)/metres,1.08,12.);
            small+=horizonPair(uv,pixel,z,metres,direction*radius,.052);
            direction=mul(float2x2(.707107,-.707107,.707107,.707107),direction);
        }
        shade+=small*.071*(1.-smoothstep(.0021,.0044,metres));
    }
    return 1.-min(.5,shade)*(1.-smoothstep(18.,40.,z));
}
// Retain linear depth beside HDR colour to reject newly exposed surfaces.
// Static inspection frames sample exactly four positions with no reprojection.
float4 temporalPS(float4 pos:SV_Position):SV_Target {
    float2 pixel=1./f.screen.xy;
    float2 uv=pos.xy*pixel;
    float d=sceneDepth.Load(int3(pos.xy,0));
    float4 raw=sceneColor.Load(int3(pos.xy,0));
    float4 current=float4(raw.rgb,linearDepth(d));
    [branch]if(raw.a>1.72)current.rgb=skinScatter(raw,uv,current.a);
    // The water has its own meniscus, submerged contact and reflection.
    // Opaque bed depth is captured immediately before the water pass.
    bool liquid=d<bedDepth.Load(int3(pos.xy,0));
    float shade=1.;
    [branch]if(!liquid)shade=contactShade(uv,pixel,current.a);
    if(raw.a<1.)shade=lerp(1.,shade,saturate(raw.a));
    float transmission=shade*shade;
    current.rgb*=transmission;
    float weight=f.temporal.x;
    if(weight<=0.)return current;
    if(f.temporal.y>.5) {
        current.rgb=lerp(current.rgb,previousColor.Load(int3(pos.xy,0)).rgb,weight);
        return current;
    }
    float4 world=mul(f.invViewProj,float4(uv*2.-1.,d,1.));
    float4 before=mul(f.previousViewProj,world);
    if(before.w<=0.)return current;
    float2 prior=.5+.5*before.xy/before.w;
    if(any(prior<pixel*.5)||any(prior>1.-pixel*.5))return current;
    float oldZ=previousColor.SampleLevel(pointSampler,prior,0).a;
    float expectedZ=before.w/max(.000001,world.w);
    if(abs(expectedZ-oldZ)>max(.08,.027*expectedZ))return current;

    float3 above=sceneColor.SampleLevel(pointSampler,uv-float2(0,pixel.y),0).rgb;
    float3 below=sceneColor.SampleLevel(pointSampler,uv+float2(0,pixel.y),0).rgb;
    float3 left=sceneColor.SampleLevel(pointSampler,uv-float2(pixel.x,0),0).rgb;
    float3 right=sceneColor.SampleLevel(pointSampler,uv+float2(pixel.x,0),0).rgb;
    float3 lo=min(current.rgb,transmission*min(min(above,below),min(left,right)));
    float3 hi=max(current.rgb,transmission*max(max(above,below),max(left,right)));
    float3 past=clamp(previousColor.SampleLevel(clampSampler,prior,0).rgb,lo,hi);
    float response=abs(luma(past-current.rgb))/(luma(hi)+.055);
    weight*=1.-.55*smoothstep(.21,.69,response);
    weight*=1.-.67*smoothstep(2.,21.,length((prior-uv)*f.screen.xy));
    current.rgb=lerp(current.rgb,past,weight);
    return current;
}
float3 smoothEdge(float2 uv,float2 pixel) {
    float3 center=sampleColor(uv);
    float a=luma(sampleColor(uv-pixel));
    float b=luma(sampleColor(uv+pixel*float2(1,-1)));
    float c=luma(sampleColor(uv+pixel*float2(-1,1)));
    float d=luma(sampleColor(uv+pixel));
    float lo=min(luma(center),min(min(a,b),min(c,d)));
    float hi=max(luma(center),max(max(a,b),max(c,d)));
    if(hi-lo<max(.045,.145*hi))return center;
    float2 tangent=float2((c+d)-(a+b),(a+c)-(b+d));
    float gain=rcp(min(abs(tangent.x),abs(tangent.y))+.017+.028*(a+b+c+d));
    float2 offset=clamp(tangent*gain,-6.,6.)*pixel;
    float3 inner=(sampleColor(uv-offset/6.)+sampleColor(uv+offset/6.))*.5;
    float3 neighbors=.5*inner+.25*(sampleColor(uv-.5*offset)+sampleColor(uv+.5*offset));
    float y=luma(neighbors);
    return lerp(center,(y<lo||y>hi)?inner:neighbors,.86);
}
float3 shine(float2 uv) {
    float3 c=stableColor.SampleLevel(clampSampler,uv,0).rgb;
    return min(1.5,c)*smoothstep(.57,1.15,max(c.r,max(c.b,c.g)));
}
// Portrait studies only. Use the same completed HDR scene and depth as
// gameplay. Reject taps across the subject boundary so a nearby cheek
// cannot darken the distant sky or pull a bright lantern over the face.
float3 focusColor(float2 uv,float2 pixel,float z,out float sharpness) {
    float radius=min(f.screen.y*.028,abs(1.-f.lens.x/z)*f.lens.y);
    sharpness=1.-smoothstep(.56,2.74,radius);
    float3 center=sampleColor(uv);
    if(radius<.56)return center;
    float4 result=float4(stableColor.SampleLevel(clampSampler,uv,0).rgb,1.);
    // Rotate the aperture per pixel to keep discrete taps from imprinting
    // a fixed pattern on bright signs and lamps. Stable for a static camera.
    float phase=6.283185*grain4(floor(uv*f.screen.xy)).r;
    float2 d=float2(cos(phase),sin(phase));
    [loop]for(int tap=0;tap<64;tap++) {
        float2 offset=d*sqrt((tap+.5)/64.)*radius;
        float4 p=stableColor.SampleLevel(clampSampler,uv+pixel*offset,0);
        float border=min(z,p.a);
        float limit=.066+.047*border;
        // Once behind the subject, integrate the whole distant background.
        float valid=max(1.-smoothstep(limit,2.*limit,abs(p.a-z)),
                        smoothstep(f.lens.x+.17,f.lens.x+.46,border));
        result+=float4(p.rgb,1.)*valid;
        d=mul(float2x2(-.7373689,-.6754903,.6754903,-.7373689),d);
    }
    return lerp(displayCurve(result.rgb/result.a),center,sharpness);
}
float4 resolvePS(float4 pos:SV_Position):SV_Target {
    float2 pixel=1./f.screen.xy;
    float2 uv=pixel*pos.xy;
    float z=depthAt(uv);
    float sharpness=1.;
    float3 c;
    [branch]if(f.lens.x>0.)c=focusColor(uv,pixel,z,sharpness);
    else c=f.temporal.z>.5?sampleColor(uv):smoothEdge(uv,pixel);
    float2 s=pixel*clamp(f.screen.y/540,.8,3.4);
    float3 glow=0;
    [unroll]for(int n=0;n<12;n++){
        float a=n*2.39996;
        float2 offset=float2(sin(a),cos(a))*(1.+n*.82)*s;
        glow+=shine(uv+offset)*(1.-.058*n);
    }
    c+=glow*.038*sharpness*(1.-saturate(c));
    c=lerp(luma(c).xxx,c,.94);
    if(f.field.w>.5) {
        // Cool skylight in the shadows, a small warm lift in direct
        // light. Leave the station's practical lights at their own white.
        float outside=smoothstep(38.,61.,max(abs(f.eyeTime.x),abs(f.eyeTime.z)));
        float level=luma(c);
        float3 rich=lerp(level.xxx,c,1.113);
        float3 lift=lerp(float3(.911,.982,1.03),float3(1.061,1.026,.973),smoothstep(.074,.575,level));
        lift=lerp(lift,float3(.976,1.013,1.028),smoothstep(.381,.726,level));
        float power=1.+.41*(level-.33)*(1.-level);
        rich=(rich*lift)*power;
        c=lerp(c,rich,outside*.803);
        float2 screen=(pos.xy-f.screen.xy*.5)/f.screen.y;
        float r=length(screen);
        float border=smoothstep(.219,.716,r);
        float wound=smoothstep(.0,.86,f.hunterState.z);
        float impact=smoothstep(.59,.98,f.hunterState.y);
        c*=1.-.29*border*wound;
        c+=border*(wound*.16*float3(.67,.107,.039)+impact*.107*
                 (f.state.y>.5?float3(1.,.56,.19):float3(.288,.827,1.)));
        c*=1.-.21*border*f.hunterState.w;
    }
    c+=.015*(grain4(pos.xy).g-.5);
    return float4(saturate(c),1.);
}
