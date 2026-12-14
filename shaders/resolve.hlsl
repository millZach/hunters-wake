#include "common.hlsli"
[[vk::binding(8,0)]] Texture2D<float4> sceneColor;
[[vk::binding(9,0)]] Texture2D<float> sceneDepth;
[[vk::binding(15,0)]] Texture2D<float4> previousColor;
[[vk::binding(16,0)]] Texture2D<float4> stableColor;

float4 resolveVS(uint id:SV_VertexID):SV_Position {
    return float4(float2((id<<1)&2,id&2)*2-1,0,1);
}
float3 sampleColor(float2 uv) {
    // Linear-light floating point until the SDR display transform. Preserve
    // contrast below middle grey and roll bright lamps into the shoulder.
    float3 light=stableColor.SampleLevel(clampSampler,uv,0).rgb;
    float peak=max(.001,max(light.r,max(light.g,light.b)));
    float mapped=peak<.51?peak:.51+.49*(1.-exp(-2.04*(peak-.51)));
    return toDisplay(light*(mapped/peak));
}
float luma(float3 c) {return dot(c,float3(.249,.666,.085));}
float depthAt(float2 uv) {
    // Perspective projection in renderer.cpp, 0.045 to 392 metres.
    float d=sceneDepth.SampleLevel(pointSampler,uv,0);
    return .045/(1.-d*(1.-.045/392.));
}
// Retain linear depth beside HDR colour to reject newly exposed surfaces.
// Static inspection frames sample exactly four positions with no reprojection.
float4 temporalPS(float4 pos:SV_Position):SV_Target {
    float2 pixel=1./f.screen.xy;
    float2 uv=pos.xy*pixel;
    float d=sceneDepth.Load(int3(pos.xy,0));
    float4 current=float4(sceneColor.Load(int3(pos.xy,0)).rgb,.045/(1.-d*(1.-.045/392.)));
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
    float3 lo=min(current.rgb,min(min(above,below),min(left,right)));
    float3 hi=max(current.rgb,max(max(above,below),max(left,right)));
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
float contactShade(float2 uv,float2 pixel,float z) {
    if(z>40)return 1;
    const float2 axis[6]={float2(1,0),float2(0,1),float2(.707,.707),
                           float2(.707,-.707),float2(.924,.383),float2(.383,-.924)};
    float coverage=0;
    // Opposite samples cancel over flat slopes. Reject distant silhouettes.
    [unroll]for(int k=0;k<6;k++) {
        float radius=clamp((.045+.044*k)*f.screen.y/(1.42*z),1,27);
        float2 p=pixel*round(axis[k]*radius);
        float2 dz=z-float2(depthAt(uv+p),depthAt(uv-p));
        float halfSize=radius*z*1.42/f.screen.y;
        float2 elevation=dz*rsqrt(halfSize*halfSize+dz*dz);
        elevation*=1-smoothstep(.29,1.35,abs(dz));
        coverage+=saturate(elevation.x+elevation.y-.084);
    }
    return 1.-coverage*.103*(1.-smoothstep(18,40,z));
}
float3 shine(float2 uv) {
    float3 c=stableColor.SampleLevel(clampSampler,uv,0).rgb;
    return min(1.5,c)*smoothstep(.57,1.15,max(c.r,max(c.b,c.g)));
}
float4 resolvePS(float4 pos:SV_Position):SV_Target {
    float2 pixel=1./f.screen.xy;
    float2 uv=pixel*pos.xy;
    float z=depthAt(uv);
    float3 c=f.temporal.z>.5?sampleColor(uv):smoothEdge(uv,pixel);
    c*=contactShade(uv,pixel,z);
    float2 s=pixel*clamp(f.screen.y/540,.8,3.4);
    float3 glow=0;
    [unroll]for(int n=0;n<12;n++){
        float a=n*2.39996;
        float2 offset=float2(sin(a),cos(a))*(1.+n*.82)*s;
        glow+=shine(uv+offset)*(1.-.058*n);
    }
    c+=glow*.038*(1.-saturate(c));
    c=lerp(luma(c).xxx,c,.94);
    c+=.015*(grain4(pos.xy).g-.5);
    return float4(saturate(c),1.);
}
