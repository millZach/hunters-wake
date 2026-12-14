#include "common.hlsli"

struct Rain {
    float4 h:SV_Position;
    float a:TEXCOORD0;
    float2 strip:TEXCOORD1;
};
float rand1(float n) {
    float x=frac(n*.1031);
    x*=x+33.33;
    return frac(x*(x+x));
}
Rain rainVS(uint n:SV_VertexID) {
    const float2 strip[6]={float2(-1,0),float2(1,0),float2(1,1),
                           float2(1,1),float2(-1,1),float2(-1,0)};
    uint id=n/6;
    float2 vertex=strip[n%6];
    float3 seed=float3(rand1(id+1),rand1(id+4221),rand1(id+15213));
    float t=f.eyeTime.w;
    float3 p,trail;
    float opacity;
    if(id<10800) {
        // Wind is integrated in world space. Turning the head does not
        // move the rain with the camera. Near drops fade before crossing
        // the focus point and the world geometry clips the far side.
        float3 volume=float3(34,18,34);
        float3 speed=float3(2.76+seed.x*.68,-13.86,.94)*(.878+seed.z*.29);
        float gust=.49*t+seed.y*.317;
        float3 world=seed*volume+speed*t+float3(1.126,.0,-.308)*sin(gust);
        float3 rel=(frac((world-f.eyeTime.xyz)/volume+.5)-.5)*volume;
        p=f.eyeTime.xyz+rel;
        float d=length(rel);
        float wet=(1.-indoor(p))*smoothstep(.93,3.61,d)*(1.-smoothstep(11.,18.,d));
        float lens=smoothstep(2.1,7.5,d);
        opacity=wet*(.173+.246*seed.z)*(.69+.43*lens);
        trail=(speed+float3(.552,.0,-.151)*cos(gust))*(.009+.011*seed.x);
    } else {
        // Water gathers at fixed seams on the deck and shelter roofs.
        // Gravity stretches each drop on its way to the rising water.
        bool dock=id<11400;
        float side=(id&1)?1.:-1.;
        float anchor=floor(seed.x*(dock?65.:37.));
        float x=dock?-10.92+anchor*.405:-7.96+anchor*.47;
        float z=-2.+side*(dock?4.144:18.032);
        float y=dock?3.078:4.589;
        float cycle=t*(.91+.33*seed.z)+seed.y;
        float age=frac(cycle);
        float noise=rand1(anchor*77.+floor(cycle)*.074);
        p=float3(x+.052*(seed.z-.5),y-4.908*age*age,z+side*.026*seed.z);
        p.x+=age*(.034+.221*age);
        float d=length(p-f.eyeTime.xyz);
        opacity=(.209+.379*seed.x)*step(.334,noise)*smoothstep(.51,1.37,d)*(1.-smoothstep(9.,23.,d));
        trail=float3(.013*age,-.027-.156*age,0);
    }
    Rain o;
    float3 tail=p-trail*vertex.y;
    o.h=mul(f.viewProj,float4(tail,1));
    float width=(id<10800?.82:1.18)+.69*seed.y;
    o.h.x+=vertex.x*width*o.h.w/f.screen.x;
    o.a=opacity*step(max(.006,f.screen.z),p.y)*f.sun.w;
    o.strip=vertex;
    return o;
}
float4 rainPS(Rain i):SV_Target {
    float lobe=(1.-.79*abs(i.strip.x))*(1.-.81*i.strip.y);
    return float4(.548,.687,.774,i.a*lobe);
}
