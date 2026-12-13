#include "common.hlsli"
[[vk::binding(8,0)]] Texture2D<float4> sceneColor;
[[vk::binding(9,0)]] Texture2D<float> sceneDepth;

float4 resolveVS(uint id:SV_VertexID):SV_Position {
    return float4(float2((id<<1)&2,id&2)*2-1,0,1);
}
float3 sampleColor(float2 uv) {return sceneColor.SampleLevel(clampSampler,uv,0).rgb;}
float luma(float3 c) {return dot(c,float3(.249,.666,.085));}
float depthAt(float2 uv) {
    // Perspective projection in renderer.cpp, 0.045 to 392 metres.
    float d=sceneDepth.SampleLevel(pointSampler,uv,0);
    return .045/(1.-d*(1.-.045/392.));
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
    float3 c=sampleColor(uv);
    return c*smoothstep(.76,.983,max(c.r,max(c.b,c.g)));
}
float4 resolvePS(float4 pos:SV_Position):SV_Target {
    float2 pixel=1./f.screen.xy;
    float2 uv=pixel*pos.xy;
    float z=depthAt(uv);
    float3 c=smoothEdge(uv,pixel);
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
