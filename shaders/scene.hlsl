#include "common.hlsli"

struct InVertex {
    [[vk::location(0)]] float3 p:POSITION;
    [[vk::location(1)]] float3 n:NORMAL;
    [[vk::location(2)]] uint rgb:COLOR0;
    [[vk::location(3)]] uint kind:TEXCOORD0;
};
struct Surface {
    float4 h:SV_Position;
    float3 pos:TEXCOORD0;
    float3 normal:TEXCOORD1;
    nointerpolation float3 color:COLOR0;
    nointerpolation uint kind:TEXCOORD2;
};
float3 worldPoint(float3 p) {
    if (item.animation.y==1 || item.animation.y==2) {
        float cycle=sin(item.animation.w)*item.animation.z;
        float lift=abs(cos(item.animation.w))*.044*item.animation.z;
        float leg=1-smoothstep(.53,.955,p.y);
        float arm=smoothstep(.20,.314,abs(p.x))*smoothstep(.54,.85,p.y)*(1-smoothstep(.92,1.41,p.y));
        p.z+=sign(p.x)*(.305*leg-.254*arm)*cycle;
        p.y+=lift*(1-leg)+leg*.13*max(0,sign(p.x)*cos(item.animation.w))*item.animation.z;
        p.y+=.005*sin(f.eyeTime.w*3.9)*smoothstep(.88,1.43,p.y);
    }
    return mul(item.model,float4(p,1)).xyz;
}
Surface sceneVS(InVertex v) {
    Surface o;
    o.pos=worldPoint(v.p);
    o.h=mul(item.animation.x>.5 ? f.mirrorProj:f.viewProj,float4(o.pos,1));
    o.normal=normalize(mul((float3x3)item.model,v.n));
    o.color=float3((v.rgb>>16)&255,(v.rgb>>8)&255,v.rgb&255)/255.;
    o.kind=v.kind;
    return o;
}
float4 shadowVS(InVertex v):SV_Position {
    return mul(f.sunProj,float4(worldPoint(v.p),1));
}
float coverShade(float3 p,float4 q) {
    float2 edge=max(abs(p.xz-q.xz)-float2(1.16,.34),0);
    return (1-.57*q.w*exp(-4*length(edge)-abs(p.y-q.y)*3));
}
float3 illuminate(Surface i, bool mirror) {
    float3 p=i.pos;
    float3 eye=f.eyeTime.xyz;
    if(mirror) eye.y=2*f.screen.w-eye.y;
    float3 view=normalize(eye-p);
    float depth=length(eye-p);
    float3 n=normalize(i.normal);
    n*=dot(n,view)<0?-1.:1.;
    float up=saturate(n.y);
    float3 c=i.color;
    float2 plane=abs(n.y)>.66 ? p.xz:float2(abs(n.x)>.68?p.z:p.x,p.y);
    float2 key=plane+float2(p.x+p.z,p.y)*.17;
    float4 fine=grain4(key*49.);
    float4 flake=grain4(key*8.);
    float4 rock=grain4(key*.61);
    float patch=bandNoise(key*1.09);
    float dark=indoor(p);
    float shadow=visibility(p,n);
    float rough=.63;
    float glint=.12;
    float stain=0;
    float large=bandNoise(float2(plane.x*6.8,plane.y*.48)+p.xz*.08);
    float surfaceAO=1;
    float emissive=0;
    float ripple=0;
    if(i.kind==0 || i.kind==3 || i.kind==20 || i.kind==19) {
        float runoff=smoothstep(.33,.78,large*.68+rock.z*.32);
        float pores=smoothstep(.52,.81,flake.a)*smoothstep(.53,.87,fine.a);
        c*=.64+.36*rock.y+.21*flake.x+.13*fine.y;
        c*=1-.48*pores;
        float wear=(1-up)*runoff;
        c=lerp(c,float3(.36,.218,.118),wear*smoothstep(.48,.81,rock.a)*.92);
        c*=1-.42*wear;
        if(i.kind==0) {
            float2 seam=abs(frac(plane/float2(3.6,2.35)+.5)-.5);
            float joint=1-smoothstep(.001,.006,min(seam.x,seam.y));
            c*=1-joint*.51*(1-smoothstep(20,49,depth));
            stain=(1-smoothstep(.10,1.56,p.y+.37*(patch-.5)))*(1-up);
            c=lerp(c,float3(.134,.175,.12)+flake.g*.063,stain*.84);
            float chipped=smoothstep(.62,.79,flake.b)*fine.z;
            c*=1-.27*chipped;
            if(up>.92 && p.y<.05){
                float wet=bandNoise(p.xz*.69+.35*rock.xy)+.092*flake.y+.032*fine.x;
                ripple=.12+.88*smoothstep(.51,.655,wet);
                c*=(.59+.33*patch)*(1-.15*ripple);
            }
        }
        if(i.kind==19) c*=.7+.36*fine.r;
        rough=.48-.19*ripple;
        glint=.23+.55*ripple;
    } else if(i.kind==1 || i.kind==2 || i.kind==6 || i.kind==13 || i.kind==18) {
        float wear=saturate(large*.46+flake.g*.32+fine.b*.22);
        float rust=smoothstep(.42,.65,wear);
        if(i.kind==1){
            c=lerp(c,float3(.299,.167,.092),rust*.85);
            c=lerp(c,float3(.43,.45,.405),smoothstep(.66,.77,fine.a*.43+flake.x*.57)*.81);
        } else {
            c=lerp(c,float3(.437,.218,.107),.64*rust*rust);
        }
        if(i.kind==13){
            float2 grid=abs(frac(plane*float2(19.,8.4))-.5);
            c*=.35+.68*smoothstep(.26,.45,max(grid.x,grid.y));
        }
        if(i.kind==18) c*=lerp(.24,1.,step(.5,frac((p.y+p.x*.4+p.z*.5)*3.6)));
        c*=.64+.38*fine.x+.23*flake.b;
        rough=.33+.27*rust;glint=.51;
    } else if(i.kind==4 || i.kind==15) {
        float tm=bandNoise(p.xz*.09+p.y*.14+flake.xy*.025);
        float bands=bandNoise(float2(plane.x*.51,plane.y*2.83+.21*plane.x+tm*2.));
        c*=.28+tm*.76+.31*flake.r+.34*bands;
        c=lerp(c,float3(.135,.184,.098)*(.73+.61*flake.r),smoothstep(.31,.77,patch)*saturate(n.y*1.62));
        float snow=smoothstep(50,71,p.y+21*(tm-.5))*smoothstep(.49,.89,n.y+tm*.22);
        c=lerp(c,float3(.695,.754,.78),snow);
        rough=.64;
    } else if (i.kind==5 || i.kind==9) {
        c*=(.58+.41*flake.g+.29*fine.b)*(.68+.48*patch);
        glint=.04;
    } else if (i.kind==7 || i.kind==8 || i.kind==23) {
        if (i.kind==8) c=lerp(c,float3(.33,.91,.86),f.state.x);
        emissive=i.kind==23 ? .93+.16*sin(f.eyeTime.w*4):1.;
    } else if (i.kind==10) {
        rough=.21;glint=.72;
        c*=.58+.42*large;
    } else if (i.kind==16) {
        glint=.68;rough=.36;
        c*=float3(.89,.93,.98)+.21*sin(67*plane.y+flake.y*3.);
    } else if(i.kind==17) {
        c*=.78+.34*fine.x;
        rough=.83;
    } else {
        c*=.78+.21*fine.r+.12*flake.y;
    }
    // Fine wet relief is strongest within arm's reach.
    float relief=(i.kind==0?.115:.069)*saturate(1.-depth/43.);
    float3 bumpy=normalize(n+relief*(fine.xyz-.5)+relief*.79*(flake.yzw-.5));
    float3 sky=lerp(float3(.305,.355,.37),float3(.70,.795,.885),saturate(bumpy.y*.52+.48));
    float3 direct=light*saturate(dot(bumpy,f.sun.xyz))*shadow*.45;
    float3 H=normalize(view+f.sun.xyz);
    float spec=pow(saturate(dot(bumpy,H)),lerp(97,8,rough))*shadow;
    float fr=pow(1-saturate(dot(view,bumpy)),4);
    float wet=saturate(up*.83+.035);
    float3 surf=c*(sky+direct)*lerp(1,.392,dark);
    float3 skyColor=lerp(float3(.19,.24,.26),float3(.69,.773,.84),saturate(reflect(-view,bumpy).y*1.15+.37));
    surf+=glint*((.24*spec+.06)*light+.34*skyColor*fr)*(1-.86*dark);
    if(i.kind==10) surf=lerp(surf,skyColor*(.68+large*.15),.42+fr*.47);
    if(up>.92 && p.y<.04 && i.kind==0) {
        float2 dx=abs(p.xz-f.contact.xz);
        surfaceAO=1-.73*exp(-dot(dx,dx)*2.7)*f.contact.w*exp(-abs(f.contact.y-p.y));
        surfaceAO*=coverShade(p,f.coverA)*coverShade(p,f.coverB);
        float2 tunnel=float2(min(abs(p.x-4.79),abs(p.x-10.22)),max(abs(p.z+2)-4.22,0));
        surfaceAO*=1-.5*exp(-1.7*length(tunnel));
        float stepBase=length(float2(max(abs(p.x-1.8)-1.88,0),abs(abs(p.z+2)-12.)));
        surfaceAO*=1-.42*exp(-stepBase*3);
        if(!mirror) {
            float2 uv=i.h.xy/f.screen.xy;
            float2 cell=p.xz*2.65;
            float4 seed=grain4(floor(cell));
            float2 d=frac(cell)-lerp(.29,.71,seed.xy);
            float age=frac(f.eyeTime.w*1.46+seed.z);
            float impact=(1.-age)*exp(-abs(length(d)-.29*age)*101);
            float2 delta=(flake.rg-.5)*.009+(fine.rb-.5)*.004+impact*d*.17;
            float3 ref=reflectionMap.SampleLevel(clampSampler,uv+delta,0).rgb;
            surf=lerp(surf,ref*.94,saturate(ripple*(.39+.66*fr)));
            surf+=.22*impact*ripple;
        }
    }
    surf*=surfaceAO;
    surf+=lamps(p)*(.18+.26*wet)*(.46+c);
    if(item.animation.y==3) surf+=float3(.13,.055,.005)*(.8+.2*sin(f.eyeTime.w*4));
    surf=lerp(surf,c*(1.2+.13*emissive),saturate(emissive));
    return fogAt(p,surf,depth);
}
float4 scenePS(Surface i):SV_Target {
    return float4(sceneTint(illuminate(i,false),i.h.xy/f.screen.xy),1);
}
float4 mirrorPS(Surface i):SV_Target {
    clip(i.pos.y-f.screen.w-.012);
    return float4(saturate(illuminate(i,true)),1);
}
