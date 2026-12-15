#include "common.hlsli"
#include "sea.hlsli"

// A ribbon at the lip becomes jets, separated drops, then an aerated
// cloud over the plunge pool. Travel is in metres and seconds. The view
// only orients the small cross section of each falling parcel.
struct Spray {
    float4 h:SV_Position;
    float2 disk:TEXCOORD0;
    float3 center:TEXCOORD1;
    nointerpolation float4 material:TEXCOORD2;
    nointerpolation float4 mixin:TEXCOORD3;
};
float uniformDrop(uint v) {
    v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;v^=v>>16;
    return float(v>>8)*(1./16777216.);
}
Spray parcel(float3 center,float3 velocity,float halfWidth,float halfLength,
             float alpha,float value,float style,float2 corner,float3 seed) {
    float3 toEye=f.eyeTime.xyz-center;
    float dist=max(length(toEye),.01);
    float3 ray=toEye/dist;
    float3 across=cross(ray,velocity);
    across*=rsqrt(max(1e-8,dot(across,across)));
    float3 axis=cross(across,ray);
    float scale=saturate(dist/(halfWidth*2.4));
    // A nearby parcel can cross the eye in one tick. Fade that parcel
    // before its projected length covers the view. Mist keeps its volume.
    if(item.animation.x<8. && style!=2.) {
        float span=max(halfWidth,halfLength);
        float near=smoothstep(.126+span*.65,.38+span*2.39,dist);
        alpha*=near;
        scale*=lerp(.316,1.,near);
    }
    float3 p=center+(across*(corner.x*halfWidth)+axis*(corner.y*halfLength))*scale;
    Spray o;
    o.h=mul(f.viewProj,float4(p,1));
    o.disk=corner;
    o.center=p;
    o.material=float4(value,alpha*scale,style,halfWidth);
    o.mixin=float4(seed,dist);
    return o;
}

// The same wave hits solid ground a little earlier than the airborne
// spray reaches its peak. Sample the sea at release, then let each
// droplet coast and fall without snapping back to the next crest.
Spray shoreSpray(uint id,float2 corner,float4 at,float2 inward) {
    uint key=id*613091u+uint(item.animation.x)*948247u;
    float4 a=float4(uniformDrop(key),uniformDrop(key+1),uniformDrop(key+2),uniformDrop(key+3));
    float4 b=float4(uniformDrop(key+4),uniformDrop(key+5),uniformDrop(key+6),uniformDrop(key+7));
    float2 along=float2(-inward.y,inward.x);
    float2 root=at.xz+along*((a.z-.5)*3.311)-inward*(.047+.442*a.y);
    bool mist=id<39;
    bool flume=id>=39&&id<95;
    float span=mist?1.04:.786;
    float age=frac(f.eyeTime.w/span+a.w);
    float t=age*span;
    float4 bed=shoal(root);
    SeaState release=seaAt(root,bed,f.eyeTime.w-t);
    float h=release.height;
    float roller=.737*sin(release.front)+.263*sin(2.*release.front-.68);
    float curl=smoothstep(.26,1.07,roller+1.15*h+.161*(b.w-.5));
    float wash=release.beach*curl*smoothstep(-.032,.194,release.depth+h)
               *(1.-smoothstep(.53,1.85,release.depth));
    wash*=outsidePort(root)*(1.-smoothstep(29.,51.,length(f.eyeTime.xyz-at.xyz)));
    float speed=(.47+.53*at.w)*(.63+.37*curl);
    float lift=(1.032+2.923*a.x*a.x)*speed;
    float2 drift=inward*(.693+1.572*b.z)*(1.-1.73*b.y*at.w)+along*(b.w-.5)*2.482;
    float3 velocity=float3(drift.x,lift,drift.y);
    float3 start=float3(root.x,at.y+h-.029,root.y);
    float3 p;
    float r,len,opacity;
    if(mist) {
        p=start+float3(drift.x+.59,.314+.662*b.x,drift.y)*t;
        r=.14+.589*t;
        len=r*(.431+.418*b.y);
        opacity=.112*wash*smoothstep(0.,.154,age)*(1.-smoothstep(.18,.97,age));
    } else {
        p=start+velocity*t-float3(0.,4.905*t*t,0.);
        velocity.y-=9.81*t;
        float fan=smoothstep(.0,.61,age);
        r=.0023+.0117*b.x*b.x;
        len=r+.0068*length(velocity);
        opacity=.687*wash*smoothstep(.0,.057,age)*(1.-smoothstep(.694,.968,age));
        if(flume) {
            r=.058+.094*b.x;
            len=r+.059*length(velocity);
            opacity*=.637*(1.-fan);
        }
    }
    if(opacity<.003) {
        Spray empty=(Spray)0;
        empty.h=float4(0,0,-1,1);
        return empty;
    }
    return parcel(p,velocity,r,len,opacity,.664+.262*b.y,(mist||flume)?2.:1.,corner,float3(a.w,b.x,b.w));
}
// Follow the water from its actual notch at release. The underlying sheet,
// the loose jets and the splash back into the pool follow the same arc.
struct Flight {
    float3 pos;
    float2 velocity;
    float pulse,channel,feed;
};
Flight falling(float4 from,float4 to,float s,float air,float age,float release) {
    float z=from.z+s*from.w;
    float t=age*air;
    float offset=.137*sin(1.42*z)+.118*sin(3.18*z+.69)+.053*sin(4.37*z);
    float pulse=sin(release*4.16+4.76*s)+.57*sin(release*7.91-s*6.53);
    float channel=.47*sin(z*2.58+from.x)+.313*sin(z*5.5)+.217*sin(z*10.31);
    // Deeper notches carry thicker tongues. The stone deflects them toward
    // opposite shoulders, leaving an air slot in the lee of the spur.
    float flow=.62*sin(1.69*z-.74*from.x)+.28*sin(3.37*z+from.z)+.1*sin(5.8*z);
    float feed=.51*flow+.36*channel+.168*pulse;
    float gap=(s-to.w)*from.w;
    float divert=gap*exp(-1.27*gap*gap);
    float speed=.945-.15*s*s+.12*sin(7.31*s)+.064*pulse+.294*feed;
    float wind=sin(t*3.53+release*2.66+s*2.81);
    float fold=.121*sin(z*6.37-release*5.03)+.067*sin(14.61*z-2.84*release);
    float2 throwAtFoot=float2((to.x-from.x)*speed+fold-.157,
        to.z-from.z+s*.54+divert*1.42+.382*sin(z*2.53)+.14*pulse);
    Flight parcel;
    parcel.pos.y=from.y-4.905*t*t-.9*t+.046*pulse;
    parcel.pos.xz=float2(from.x+offset,z)+age*throwAtFoot;
    parcel.pos.z+=age*age*(.347*wind+.13*sin(t*5.71+s*4.25));
    parcel.velocity=throwAtFoot/air;
    parcel.pulse=pulse;parcel.channel=channel;parcel.feed=feed;
    return parcel;
}
Spray fallsVS(uint idx:SV_VertexID) {
    const float2 corners[6]={float2(-1,-1),float2(1,-1),float2(1,1),
                             float2(1,1),float2(-1,1),float2(-1,-1)};
    uint id=idx/6;
    float2 corner=corners[idx%6];
    float time=f.eyeTime.w;
    float3 center,velocity;
    float halfWidth,halfLength,alpha,value,style;
    float4 from=float4(item.model[0][0],item.model[1][0],item.model[2][0],item.model[3][0]);
    float4 to=float4(item.model[0][1],item.model[1][1],item.model[2][1],item.model[3][1]);
    [branch] if(item.animation.x>=8.)return shoreSpray(id,corner,from,to.xz);
    float width=from.w;
    float drop=from.y-to.y;
    float air=(sqrt(.81+19.62*drop)-.9)/9.81;
    float spread=width/3.8;
    // A continuous sheet under the spray catches small folds at the
    // brink. Each column has a slightly different exit velocity. Time
    // since release stretches the folds as the water accelerates.
    const uint columns=66,rows=28;
    if(id<columns*rows) {
        float2 cell=float2(id%columns,id/columns)+.5+.5*corner;
        float s=2.*cell.x/columns-1.;
        float age=cell.y/rows;
        Flight stream=falling(from,to,s,air,age,time-age*air);
        float3 p=stream.pos;
        Spray o;
        o.h=mul(f.viewProj,float4(p,1));
        o.disk=float2(s,age);
        o.center=p;
        o.material=float4(width,to.w,3.,air);
        o.mixin=float4(from.x,from.z,to.y,drop);
        return o;
    }
    id-=columns*rows;
    uint key=id*747796405u+1373+uint(item.animation.x)*131773u;
    float4 a=float4(uniformDrop(key),uniformDrop(key+1),uniformDrop(key+2),uniformDrop(key+3));
    float4 b=float4(uniformDrop(key+4),uniformDrop(key+5),uniformDrop(key+6),uniformDrop(key+7));
    // The near view resolves free turbulent fingers between the connected
    // core and the airborne mist. Each sample retains its launch time and
    // lateral velocity until it lands. Re-seed only on the far side of the lip.
    if(id>=5232) {
        float age=frac(a.x+time/air),t=age*air;
        float release=time-t;
        float s=2.*a.y-1.+.049*sin(release*5.71+53.*a.z);
        Flight stream=falling(from,to,s,air,age,release);
        float reach=age*(.26+.74*age);
        float fan=(b.y-.5)*(.514+1.22*b.z)*reach;
        float crosswind=(a.w-.5)*(.8+1.65*b.x)*reach;
        float turbulence=sin(8.5*s+6.73*release)*.19+sin(24.7*s-8.46*release)*.24;
        float power=saturate(.57+.64*stream.feed+.61*turbulence);
        float widthOfSlot=width>5.?.345:width>4.?.267:.176;
        float gap=smoothstep(.014,widthOfSlot,abs(s-to.w)+age*.097+.07*turbulence);
        float amount=gap*(1.-smoothstep(.81,1.08,abs(s)+.086*turbulence));
        amount*=item.animation.y*(.42+.58*power);
        if(id<11376) {
            float loose=smoothstep(.10,.87,b.w);
            float body=(.74+.58*b.w)*(.46+.61*power);
            float turbulenceScale=1.1+.86*loose;
            center=stream.pos+float3(fan,0.,crosswind)*turbulenceScale;
            center.x+=.096*age*(.22+.78*power)*sin(release*29.73+16.*s);
            center.y+=.089*(a.z-.5)+.063*turbulence;
            velocity=float3(stream.velocity.x+fan*1.23,-9.81*t-.9,stream.velocity.y+crosswind);
            halfLength=(.028+.072*a.z+.127*age)*body;
            halfWidth=(.003+.034*(1.-loose)+.024*age)*body;
            value=.571+.261*b.x+.216*power+.097*turbulence;
            alpha=amount*(.392+.303*b.w)*smoothstep(.002,.134,age)*
                  smoothstep(to.y-.02,to.y+.21,center.y);
            style=4.;
        } else {
            // Clusters of spray arc out from actual pulses where water
            // meets the rock. A splash loses momentum faster than a jet.
            // This lifetime must stay fixed between births. A changing
            // denominator in time/life skips entire arcs later in a match.
            float y0=.76+5.41*b.x*b.x+.7*b.y;
            float life=y0/4.905;
            float lifeStep=frac(a.x+time/life);
            t=lifeStep*life;
            float theta=6.283185*a.z;
            float2 splash=float2(1.12+cos(theta),sin(theta))*(.913+2.57*b.y);
            float coord=2.*a.y-1.;
            Flight impact=falling(from,to,coord,air,1.,time-t-air);
            float energy=saturate(.61+.68*impact.feed+.17*impact.pulse);
            float drag=1.-.394*t;
            center.xz=impact.pos.xz+float2(.127,.0)+splash*t*drag;
            center.y=to.y+.047+t*(y0-4.905*t);
            velocity=float3(splash.x*drag,y0-9.81*t,splash.y*drag);
            halfWidth=.002+.009*b.z*b.z;
            halfLength=.006+.0029*length(velocity)+.009*b.w;
            value=.683+.417*b.w;
            alpha=item.animation.y*(.292+.49*energy)*(1.-smoothstep(.76,1.,lifeStep));
            alpha*=smoothstep(.0,.067,lifeStep)*smoothstep(.021,.176,abs(coord-to.w));
            style=1.;
        }
        return parcel(center,velocity,halfWidth,halfLength,alpha,value,style,corner,float3(a.z,b.y,b.w));
    }
    if(id<3210) {
        float age=frac(a.x+time/air);
        float t=age*air;
        float release=time-t;
        float s=a.y*2.-1.;
        Flight stream=falling(from,to,s,air,age,release);
        float gap=abs(s-to.w);
        float pulse=stream.pulse,channel=stream.channel;
        bool loose=id>=2460;
        float split=age*(.191+.809*age);
        float cone=(loose?1.79:.884)*split;
        center=stream.pos;
        center.x+=t*.584*(a.w-.5)+cone*(b.y-.5)*1.86;
        center.y+=.201*(a.z-.5)+.028*pulse;
        center.z+=cone*(b.x-.5)*2.56;
        velocity=float3(stream.velocity.x,-9.81*t-.9,stream.velocity.y);
        float amount=(.454+.856*b.z)*(.879+.193*cos(5.89*s+release*1.85));
        halfWidth=(loose?.014:.065)*amount*(1.+.671*age)*(.55+.461*spread);
        halfLength=(.113+age*.273)*(.593+.621*b.w)*(loose?.31:1.);
        alpha=(loose?.359:.419)*(.76+.42*b.y)*(1.-.162*age);
        alpha*=.131+.869*smoothstep(-.388,.211,stream.feed+.214*age);
        alpha*=1.-smoothstep(.819,1.084,abs(s)-.083*pulse);
        // A tooth in the rock diverts the water to both sides of a notch.
        float divide=width>5.?.287:width>4.?.239:.129;
        float edge=smoothstep(.022,divide,gap+.056*age+.041*pulse);
        alpha*=edge*smoothstep(.0,.044,age)*smoothstep(to.y-.13,to.y+.34,center.y);
        value=.346+.31*a.z+.136*b.w+.072*pulse+.185*age+.115*stream.feed+.053*channel;
        value*=.9+.1*smoothstep(.0,.44,age);
        style=0.;
    } else if(id<4920) {
        // A crown sprays back up from the line of impact. Heights follow
        // the launch speed and the droplets fall back into the same pool.
        float lift=1.18+(3.76+.096*drop)*b.x*b.x;
        float life=lift/4.905;
        float fraction=frac(a.x+time/life);
        float t=fraction*life;
        float direction=6.2831853*a.y;
        float2 scatter=(1.31+3.2*a.w)*float2(.23+cos(direction),sin(direction));
        float along=a.z*2.-1.;
        Flight impact=falling(from,to,along,air,1.,time-t-air);
        center.xz=impact.pos.xz+float2(.24+.87*(b.z-.5),.72*(a.w-.5))+scatter*t;
        center.y=to.y+.078+t*(lift-4.905*t);
        velocity=float3(scatter.x,lift-9.81*t,scatter.y);
        halfWidth=.002+.009*b.y*b.y;
        halfLength=halfWidth+.0034*length(velocity);
        alpha=(.47+.421*b.z)*smoothstep(0.,.091,fraction)*(1.-smoothstep(.75,1.,fraction));
        value=.695+.371*b.w;
        style=1.;
        if(id<4100) {
            // A heavy, ragged burst rolls outward over the pool beneath
            // the finer spindrift. Leave wind-sheltered slots in the fan.
            halfWidth=(.099+.276*b.y)*(.786+.571*fraction);
            halfLength=.164+.097*b.z+.027*length(velocity);
            alpha*=.69*(1.-smoothstep(.206,.767,fraction));
            alpha*=smoothstep(.013,.194,abs(along-to.w));
            style=5.;
        }
    } else {
        bool base=id<5106;
        float age=frac(a.x+time*(base?.361+.147*b.w:.52+.293*b.w));
        float k=.186+.814*b.y;
        float3 root=lerp(from.xyz,to.xyz,base?1.:k);
        root.y=base?to.y+.079:from.y-drop*k*k;
        root.x+=(a.z-.5)*1.96;
        root.z+=(b.x-.5)*(2.*width+1.43);
        float2 wind=float2(1.642+.743*sin(.71*time+a.w*6.28),-1.26+2.53*a.z);
        float push=age*(1.52+.86*b.x);
        center=root+float3(wind.x*push,base?age*(1.07+3.72*b.y):(-2.88*age),wind.y*push);
        velocity=float3(.28,1.,.19);
        halfWidth=(base?.58:.38)+(base?2.88:1.29)*age*(.75+.57*b.w);
        halfLength=halfWidth*(.756+.342*a.y);
        alpha=(base?.068:.038)*smoothstep(.0,.18,age)*(1.-smoothstep(.19,1.,age));
        value=.511+.353*b.z;
        style=2.;
    }
    return parcel(center,velocity,halfWidth,halfLength,alpha,value,style,corner,float3(a.w,b.x,b.w));
}
[earlydepthstencil]
float4 fallsPS(Spray i):SV_Target {
    float2 disk=i.disk;
    float3 p=i.center;
    float style=i.material.z;
    float density=saturate(1.-dot(disk,disk));
    float time=f.eyeTime.w;
    float2 seed=i.mixin.xy*143.;
    if(style>4.5) {
        // A rebounding fan opens away from the point of impact. Erode its
        // rim with small holes before breaking it into the finer drops.
        float2 shape=float2(disk.x/(.89+.33*disk.y),disk.y);
        float4 big=grain4(seed+shape*2.51+time*float2(.27,-.65));
        shape.x+=.37*(big.r-.5)+.112*disk.y*disk.y;
        float4 curl=grain4(1.047*seed+shape*5.93+1.88*big.rg-.71*time);
        float4 fleck=grain4(1.914*seed+shape*15.41+1.7*curl.zw);
        float4 spray=grain4(seed+shape*34.83+1.36*fleck.rg);
        float veil=.242*big.g+.281*curl.b+.258*fleck.x+.219*spray.g;
        float edge=smoothstep(.23,.97,1.-dot(shape,shape)+1.76*(veil-.47));
        edge*=1.-smoothstep(.853,.999,max(abs(disk.x),abs(disk.y)));
        float wisps=smoothstep(.372,.731,veil+.133*(curl.y-.5));
        float brim=.49+.73*smoothstep(.422,.913,veil);
        float depth=linearDepth(bedDepth.Load(int3(i.h.xy,0)))-rcp(i.h.w);
        float alpha=i.material.y*edge*(.184+.813*wisps)*smoothstep(.0,.218,depth);
        alpha*=.72+.28*smoothstep(.83,2.,i.mixin.w);
        float3 rgb=float3(.829,.941,.962)*i.material.x*(.53+.814*brim+.11*spray.a);
        return float4(toLinear(rgb),alpha);
    }
    if(style>3.5) {
        // A stretched cluster has a narrow, coiling trail, a torn side
        // and a heavier leading tip. Do not paint an opaque oval per drop.
        float4 a=grain4(seed+disk*float2(2.27,3.78)+time*.89);
        float4 b=grain4(seed+disk*float2(5.15,8.44)+a.yz*1.85);
        float4 beads=grain4(seed+a.rg+disk*float2(8.27,19.47)+1.82*b.ra);
        float x=disk.x+.58*(a.g-.5)+.31*(b.x-.5);
        float cord=1.-smoothstep(.019,.714,abs(x)+.27*abs(disk.y)-.261*(a.z-.5));
        float mist=smoothstep(.37,.82,.42*a.a+.33*b.z+.25*b.y);
        float envelope=(.52+.48*disk.y)*smoothstep(.06,.486,density);
        float coverage=saturate(cord*(.72+mist)+.47*mist+.673*(beads.g-.48))*envelope;
        float4 speck=grain4(seed+disk*float2(15.17,31.72)+beads.zw+.934*a.ga);
        coverage*=.563+.795*smoothstep(.234,.691,.54*beads.a+.46*speck.b);
        float depth=linearDepth(bedDepth.Load(int3(i.h.xy,0)))-rcp(i.h.w);
        float lum=i.material.x*(.643+.263*a.x+.127*b.g+.247*beads.r+.16*speck.a);
        float3 rgb=lum*float3(.916,.988,1.011);
        return float4(toLinear(rgb),i.material.y*coverage*smoothstep(0.,.11,depth));
    }
    if(style>2.5) {
        float width=i.material.x,split=i.material.y,air=i.material.w;
        float s=disk.x,age=disk.y;
        float z=i.mixin.y+s*width;
        float release=time-age*air;
        // Keep a dense, folded sheet at the head. Below the crest, carve
        // moving holes right through it, leaving connected ropes only where
        // the upstream velocity and lateral feed support them.
        float2 uv=float2(z,-release);
        float4 stream=grain4(uv*float2(.73,2.91)+i.mixin.x);
        uv.x+=(.113+.413*age)*(stream.r-.5)+age*.172*(stream.a-.5);
        float4 fold=grain4(uv*float2(2.75,6.14)+i.mixin.x);
        float2 shift=uv+float2(.117,.028)*(fold.bg-.5);
        float4 comb=grain4(shift*float2(6.72,15.38)+.74*fold.ga);
        float4 thread=grain4(shift*float2(23.38,41.15)+1.076*comb.gr);
        float4 bead=grain4(shift*float2(57.3,98.6)+1.13*thread.bg);
        float lace=.257*fold.a+.292*comb.r+.287*thread.z+.164*bead.b;
        float chute=.41*fold.r+.27*comb.b+.32*stream.g;
        float slot=width>5.?.359:width>4.?.291:.176;
        float gap=abs(s-split)+age*.025+.169*(chute-.5)+.136*(comb.z-.5);
        float border=1.-smoothstep(.733,1.019,abs(s)+.228*(comb.b-.5)+.139*(thread.y-.5));
        float parting=smoothstep(.022,slot,gap);
        float channel=.62*sin(1.69*z-.74*i.mixin.x)+.28*sin(3.37*z+i.mixin.y)+.10*sin(5.8*z);
        float thin=smoothstep(-.438,.349,channel+1.19*(stream.b-.5)+1.75*(lace-.5));
        float fuel=saturate(parting*border*(.538+.91*chute));
        float3 breakup=float3(lace,thin,chute);
        float broken=smoothstep(.318,.75,dot(breakup,float3(.581,.247,.172))+.149*(bead.r-.5));
        float head=smoothstep(.006,.061,age)*(1.-smoothstep(.819,1.012,age));
        float thick=linearDepth(bedDepth.Load(int3(i.h.xy,0)))-rcp(i.h.w);
        float shear=smoothstep(.07,.86,age+.36*(.53-lace)+.064*fold.w);
        float vein=smoothstep(.263,.647,.54*thin+.22*fold.g+.24*lace);
        float body=lerp(.693+.163*vein+.125*lace,.013+.742*broken,shear);
        body*=lerp(1.,.45+.65*vein,smoothstep(.037,.38,age));
        float densityWave=smoothstep(.247,.641,.57*thin+.232*lace+.198*stream.b);
        body*=lerp(1.,.133+1.022*densityWave,smoothstep(.13,.84,age));
        float range=length(f.eyeTime.xyz-p);
        // Near the bottom the sheet breaks into free spray. At arm's
        // length render the resolved droplets through the torn backing.
        float open=smoothstep(.31,.952,age)*(1.-smoothstep(2.97,11.79,range));
        float approach=(1.-.927*open)*smoothstep(.37,1.46,range);
        float opacity=fuel*head*body*smoothstep(0.,.15,thick)*approach;
        float lip=smoothstep(.017,.231,age+.093*chute);
        float lum=.043+.558*lace+.126*thread.y+.142*bead.g+.123*lip+.149*chute+.18*(thin-.44);
        lum+=.159*(vein-.5)*(1.-smoothstep(.386,.881,age));
        float3 water=lerp(float3(.067,.245,.25),float3(.939,.978,.959),saturate(.514*lip+.931*lace));
        float3 color=water*lum*float3(.934,1.,1.024);
        return float4(toLinear(fogAt(p,color,length(f.eyeTime.xyz-p))),opacity);
    }
    float alpha=i.material.y;
    float value=i.material.x;
    if(style>1.5) {
        float4 cloud=grain4(seed+disk*2.41+time*float2(.127,-.12));
        float4 fleck=grain4(seed+disk*6.4+cloud.xy-.177*time);
        float noise=.483*cloud.r+.322*fleck.g+.195*grain4(seed+disk*15.+fleck.rb).a;
        density*=smoothstep(.123,.591,noise)*(.38+.62*density);
    } else {
        float2 uv=seed+disk*float2(4.13,4.37);
        float4 fray=grain4(uv+float2(0.,time*.82));
        float4 beads=grain4(seed+disk*float2(19.2,7.63)+fray.gb+.24*time);
        float veins=.6*fray.g+.4*beads.y;
        if(style<.5) {
            float4 cluster=grain4(seed+disk*float2(12.17,19.38)+beads.xy+2.36*fray.ba);
            float4 beads2=grain4(seed+disk*float2(25.33,46.86)+cluster.xy+1.079*beads.rg);
            float gaps=smoothstep(.271,.742,.344*cluster.z+.236*beads2.x+.42*veins);
            veins=.54*veins+.46*gaps;
            value*=.643+.698*gaps+.196*(beads2.z-.5);
        }
        float edge=disk.x+.523*(fray.r-.5)+.241*(beads.a-.5);
        float tear=1.-smoothstep(.048,.924,abs(edge)+.263*abs(disk.y));
        float coverage=saturate(density*.672+1.34*(veins-.5)+.433*tear-.11);
        density*=coverage;
        value*=.708+.49*veins+.149*beads.w;
    }
    float gap=linearDepth(bedDepth.Load(int3(i.h.xy,0)))-rcp(i.h.w);
    float fade=smoothstep(.0,max(.054,i.material.w*.84),gap);
    float3 rgb=lerp(float3(.54,.681,.717),float3(1.,1.042,1.055),value)*value;
    float fog=1.-exp(-.0048*max(0.,i.mixin.w-11.));
    rgb=lerp(rgb,float3(.567,.644,.662),fog);
    return float4(toLinear(rgb),saturate(alpha*density*fade));
}
