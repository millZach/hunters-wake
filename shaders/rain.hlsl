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
    if(id<5400 && f.eyeTime.x<-38.31) {
        // Drops detach along the actual elliptical lip of the roof.
        // The profile is shared with rain_hall() in vaults.py.
        float a=seed.x*6.2831853;
        float2 dir=float2(cos(a),sin(a));
        float r=1.422+.076*sin(3.*a)+.029*sin(7.*a);
        float top=7.593+.363*dir.x+.061*sin(4.*a);
        float seconds=sqrt((top-3.60)/4.905);
        float age=frac(seed.y+t/seconds)*seconds;
        float flux=rand1(floor(seed.x*166.)+.052);
        float radius=r-(.066-.049*age)+.19*(seed.z-.5)*(.31+age);
        p.xz=float2(-50.26,6.05)+radius*dir*float2(1.,.86);
        p.y=top-4.905*age*age;
        trail=float3(0,-.027-.239*age,0);
        opacity=(.039+.316*flux*flux)*(.31+.69*seed.z)*smoothstep(.0,.17,age);
    } else if(id<23100) {
        // Wind is integrated in world space. Turning the head does not
        // move the rain with the camera. Near drops fade before crossing
        // the focus point and the world geometry clips the far side.
        bool fine=id>=10800;
        float3 volume=fine?float3(42,23,42):float3(34,18,34);
        float3 speed=float3(3.31+seed.x*.92,-13.86,1.22)*(.878+seed.z*.29);
        float gust=.49*t+seed.y*.317;
        float3 world=seed*volume+speed*t+float3(1.126,.0,-.308)*sin(gust);
        float3 rel=(frac((world-f.eyeTime.xyz)/volume+.5)-.5)*volume;
        p=f.eyeTime.xyz+rel;
        float d=length(rel);
        float range=fine?smoothstep(2.69,6.5,d)*(1.-smoothstep(14.,21.,d)):
                         smoothstep(1.09,3.79,d)*(1.-smoothstep(11.,18.,d));
        float chamber=smoothstep(38.94,41.68,-p.x)*(1.-smoothstep(2.86,4.62,abs(p.z-6.6)));
        float wet=(1.-indoor(p))*range*(1.-.936*chamber);
        float lens=smoothstep(2.1,7.5,d);
        opacity=wet*(.181+.342*seed.z)*(.51+.79*lens)*(fine?.684:1.);
        trail=(speed+float3(.552,.0,-.151)*cos(gust))*(.009+.015*seed.x);
    } else if(id<24200) {
        // Water gathers at fixed seams on the deck and shelter roofs.
        // Gravity stretches each drop on its way to the rising water.
        bool dock=id<23700;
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
    } else {
        // At the waterline a moving shin throws a short fan of drops.
        // Sweep each ballistic arc back to its estimated point of origin.
        uint k=(id-24200)/64;
        float4 foot=f.soles[k];
        float4 body=k<2?f.contact:f.localPosition;
        float4 flow=k<2?f.flow:f.localFlow;
        float2 side=k<2?f.footAxis.xy:f.footAxis.zw;
        float depth=f.screen.z-foot.y;
        float speed=length(flow.xy);
        float push=saturate(speed*.27);
        float lift=(.72+1.61*seed.z)*(.37+.63*push);
        float cycle=frac(seed.y+t*(4.905/lift));
        float age=cycle*lift/4.905;
        float2 normal=float2(cos(6.283*seed.x),sin(6.283*seed.x));
        float2 leg=lerp(foot.xz,body.xz+side*((k&1)?.119:-.119),.82*saturate(1.2*depth));
        float2 exitSpeed=normal*(.43+seed.z*.85)+.36*flow.xy;
        p.xz=leg+normal*(foot.w+.015)+age*(exitSpeed-flow.xy);
        p.y=f.screen.z+age*(lift-4.905*age);
        trail=float3(exitSpeed.x,lift-9.81*age,exitSpeed.y)*(.008+.012*seed.z);
        opacity=(.41+.49*seed.z)*smoothstep(.014,.226,depth)*smoothstep(.67,2.44,speed)*
                (1.-smoothstep(.68,.94,cycle))*step(.001,foot.w)*body.w*flow.w;
    }
    Rain o;
    float3 tail=p-trail*vertex.y;
    o.h=mul(f.viewProj,float4(tail,1));
    // Rain stays thin in close views. The distant layer reads as a
    // curtain of finer drops blowing past the background.
    float width=(id<10800?.68:id<23100?.47:id<24200?.95:1.46)+.57*seed.y;
    width*=clamp(f.screen.y/782.,1.,2.1);
    o.h.x+=vertex.x*width*o.h.w/f.screen.x;
    o.a=opacity*step(max(.006,f.screen.z),p.y)*f.sun.w;
    o.strip=vertex;
    return o;
}
float4 rainPS(Rain i):SV_Target {
    float crossSection=saturate(1.-i.strip.x*i.strip.x);
    float head=smoothstep(0.,.113,i.strip.y);
    float lobe=crossSection*head*(1.-smoothstep(.043,1.,i.strip.y));
    return float4(.629,.746,.85,i.a*lobe);
}
