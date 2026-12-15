#include "common.hlsli"
#include "rainwell.hlsli"

struct Rain {
    float4 h:SV_Position;
    float a:TEXCOORD0;
    float2 strip:TEXCOORD1;
    nointerpolation float3 source:TEXCOORD2;
    nointerpolation float bead:TEXCOORD3;
};
Rain rainVS(uint n:SV_VertexID) {
    const float2 strip[6]={float2(-1,0),float2(1,0),float2(1,1),
                           float2(1,1),float2(-1,1),float2(-1,0)};
    uint id=n/6;
    float2 vertex=strip[n%6];
    float3 seed=float3(drainRand(id+1),drainRand(id+4221),drainRand(id+15213));
    float t=f.eyeTime.w;
    float3 p,trail;
    float opacity;
    float bead=drainRand(id+27867.);
    float width=(id<23100?.85:id<24200?.97:1.38)+.52*seed.y;
    bool hall=f.eyeTime.x<-38.31&&length(f.eyeTime.xz-poolCenter)<30.;
    if(hall&&id<outlets) {
        RunoffDrop drop=roofDrain(int(id),t);
        p=float3(drop.foot.x,drop.top-4.905*drop.age*drop.age,drop.foot.y);
        width=1.26+drop.amount;
        opacity=.824*drop.amount*smoothstep(.012,.153,drop.age);
        trail=float3(0,-.011-.078*drop.age,0);
        bead=1.;
    } else if(id<5400 && hall) {
        // Drops detach along the actual elliptical lip of the roof.
        // The profile is shared with rain_hall() in vaults.py.
        float a=seed.x*6.2831853;
        float2 dir=float2(cos(a),sin(a));
        float r=1.422+.076*sin(3.*a)+.029*sin(7.*a);
        float top=7.593+.363*dir.x+.061*sin(4.*a);
        float seconds=sqrt((top-3.60)/4.905);
        float age=frac(seed.y+t/seconds)*seconds;
        float flux=drainRand(floor(seed.x*166.)+.052);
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
        // Small drops follow the wind more closely. Integrating the same
        // gusts for position and shutter travel avoids a sliding curtain.
        bead=bead*(.43+.57*bead)*(fine?.77:1.);
        float3 speed=float3(2.47+seed.x*.89,-5.31-4.38*bead,.72+.61*seed.y);
        float2 gust=t*float2(.64,1.14)+float2(seed.y*.76,seed.x*.68);
        float3 drift=float3(1.86,0,-.761)*(1.-.33*bead);
        float3 crosswind=float3(.37,0,.572);
        float3 world=seed*volume+speed*t+drift*sin(gust.x)+crosswind*sin(gust.y);
        float3 rel=(frac((world-f.eyeTime.xyz)/volume+.5)-.5)*volume;
        p=f.eyeTime.xyz+rel;
        float d=length(rel);
        float range=fine?smoothstep(2.69,6.5,d)*(1.-smoothstep(14.,21.,d)):
                         smoothstep(1.09,3.79,d)*(1.-smoothstep(11.,18.,d));
        float chamber=smoothstep(38.94,41.68,-p.x)*(1.-smoothstep(2.86,4.62,abs(p.z-6.6)));
        float wet=(1.-indoor(p))*range*(1.-.936*chamber);
        float lens=smoothstep(2.1,7.5,d);
        float flare=.64+.56*seed.z;
        width=lerp(.94,1.87,bead)*lerp(1.53,.78,lens)*(fine?.84:1.);
        float outside=smoothstep(38.,76.,length(p.xz))*f.field.w;
        opacity=wet*(.251+.612*bead)*flare*(.397+.856*lens)*(fine?.79:1.)*(1.-.27*outside);
        float3 fall=speed+.64*drift*cos(gust.x)+1.14*crosswind*cos(gust.y);
        trail=fall*(.013+.023*seed.z);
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
        float noise=drainRand(anchor*77.+floor(cycle)*.074);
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
    // Expand across the trail in the image plane, including when the
    // player looks up along the direction of fall.
    float4 head=mul(f.viewProj,float4(p,1));
    float4 tail=mul(f.viewProj,float4(p-trail,1));
    o.h=lerp(head,tail,vertex.y);
    float2 axis=(tail.xy*head.w-head.xy*tail.w)*f.screen.xy;
    float2 across=float2(axis.y,-axis.x)*rsqrt(max(1.e-8,dot(axis,axis)));
    width*=clamp(f.screen.y/782.,1.,2.1);
    o.h.xy+=across*vertex.x*width*o.h.w/f.screen.xy;
    o.a=opacity*smoothstep(-.026,.044,p.y-max(.006,f.screen.z))*f.sun.w;
    o.strip=vertex;
    o.source=p;
    o.bead=bead;
    if(o.a<.005)o.h=float4(0,0,-1,1);
    return o;
}
float4 rainPS(Rain i):SV_Target {
    float d=i.strip.y;
    float x=i.strip.x;
    float core=exp(-2.67*x*x);
    float taper=smoothstep(0.,.113,d)*(1.-smoothstep(.32,1.,d));
    float glint=exp(-pow((d-.146)*13.,2.))*i.bead;
    float3 view=normalize(f.eyeTime.xyz-i.source);
    float back=saturate(-dot(view,f.sun.xyz));
    float3 sky=lerp(float3(.398,.472,.564),float3(.937,.951,.989),.14+.42*back+.31*i.bead);
    // The falling drops pick up the same light sources as the wet deck.
    float3 bounce=lamps(i.source,float3(0,1,0),view,1.,.79);
    float3 color=sky*(.87+.77*glint)+min(1.3,bounce*1.67);
    return float4(color,saturate(i.a)*core*taper);
}
