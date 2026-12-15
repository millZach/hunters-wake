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
        // A weather front hangs low over the sea. Keep the cool shadow
        // side saturated beside a thin, backlit break over the watershed.
        float trail=bandNoise(1.17*uv+float2(.26*wind,.37*cirrus));
        float2 sheet=float2(uv.x+.31*uv.y,.66*uv.y-.16*uv.x);
        float hem=bandNoise(sheet*4.11+float2(2.27*trail,bank+.41*wind));
        float cap=smoothstep(.24,.792,.35*trail+.38*hem+.27*bank);
        float3 vapour=lerp(float3(.286,.352,.40),float3(.702,.747,.774),cap);
        float horizon=smoothstep(.005,.174,h)*(1.-smoothstep(.21,.69,h));
        col=lerp(col,vapour,.733*horizon);
        col=lerp(float3(.521,.638,.709),col,smoothstep(-.035,.109,v.y));
        float lining=.11+.89*smoothstep(.27,.759,.49*cap+.36*gap+.15*cirrus);
        float beam=pow(ray,8.)*gapLight;
        col+=float3(.397,.272,.142)*beam*(.48+.85*lining);
        col+=float3(.697,.534,.381)*pow(ray,31.)*gapLight*lining;
        col=lerp(col,col*float3(.706,.781,.866),.74*(1.-gapLight));
        float outside=smoothstep(38.,61.,max(abs(f.eyeTime.x),abs(f.eyeTime.z)));
        float hoar=bandNoise(sheet*11.93+.38*hem+1.37*trail);
        float edge=smoothstep(.356,.745,cap*.68+hoar*.32);
        float top=smoothstep(.048,.478,v.y);
        float3 liningColor=float3(.269,.146,.044)*beam*(.318+.719*edge);
        col+=outside*(liningColor+top*((hoar-.441)*.169+.14*(edge-.633)));
    }
    if (item.animation.x<.5) col=sceneTint(col,i.h.xy/f.screen.xy);
    return float4(toLinear(col),1);
}
