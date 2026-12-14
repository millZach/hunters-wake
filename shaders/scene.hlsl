#include "common.hlsli"

struct InVertex {
    [[vk::location(0)]] float3 p:POSITION;
    [[vk::location(1)]] float3 n:NORMAL;
    [[vk::location(2)]] uint rgb:COLOR0;
    [[vk::location(3)]] uint kind:TEXCOORD0;
    [[vk::location(4)]] uint4 joints:BLENDINDICES0;
    [[vk::location(5)]] float4 weights:BLENDWEIGHT0;
    [[vk::location(6)]] float2 uv:TEXCOORD1;
};
struct Surface {
    float4 h:SV_Position;
    float3 pos:TEXCOORD0;
    float3 normal:TEXCOORD1;
    float3 rest:TEXCOORD3;
    float3 restNormal:TEXCOORD4;
    float2 uv:TEXCOORD5;
    float3 color:COLOR0;
    float openness:TEXCOORD6;
    nointerpolation uint kind:TEXCOORD2;
};
void skin(inout float3 p,inout float3 n,uint4 joints,float4 weights) {
    if(item.animation.y!=1 && item.animation.y!=2)return;
    if(item.animation.z<0)joints+=21;
    weights/=max(1.e-6,dot(weights,1.));
    float4x4 blend=f.bones[joints.x]*weights.x+f.bones[joints.y]*weights.y
                  +f.bones[joints.z]*weights.z+f.bones[joints.w]*weights.w;
    p=mul(blend,float4(p,1)).xyz;
    n=mul((float3x3)blend,n);
}
void bend(inout float3 p,InVertex v) {
    if(v.kind==44 || v.kind==45) {
        float gust=sin(f.eyeTime.w*1.97+p.x*.52+.29*p.z)+.47*sin(3.7*f.eyeTime.w+p.z*2.6);
        p.xz+=float2(.015,-.011)*gust*sqrt(saturate(v.uv.y));
        return;
    }
    if(v.kind!=32)return;
    float gust=sin(f.eyeTime.w*1.56+p.x*.42+p.z*.32)+.4*sin(f.eyeTime.w*2.34+p.y*1.85+p.z);
    float tip=saturate((.44-v.uv.y)*2.45);
    p.xz+=float2(.022,-.013)*gust*tip;
}
// Blink over the existing eyelid topology. The glint and iris travel with
// the cornea, and the lips follow the breathing cycle by less than a millimetre.
void expression(inout float3 p, uint kind) {
    if(item.animation.y!=1||p.y<1.544||p.z>-.106)return;
    float clock=f.eyeTime.w;
    float blinkPhase=fmod(clock+1.751,9.44);
    float span=min(abs(blinkPhase-1.91),abs(blinkPhase-6.17));
    float blink=1.-smoothstep(.019,.118,span);
    float2 eye=float2(abs(p.x)-.0312,p.y-1.6332);
    float tension=smoothstep(.07,.9,f.interaction.x);
    float thickness=1.-smoothstep(.009,.017,abs(eye.x));
    if(kind==27||kind==28) {
        // Tiny saccades separate inspection of the horizon from looking at a target.
        float gaze=tanh(3.*sin(clock*1.41+.23*sin(clock*4.17)));
        p.x+=gaze*lerp(.00097,.00029,tension)-sign(p.x)*.00011;
        p.y+=.0003*sin(2.42*clock);
        p.z+=.0091*blink;
    } else if(kind==26) {
        p.z+=.0089*blink;
    } else if(kind==24||kind==25) {
        float upper=smoothstep(-.001,.0024,eye.y)*(1.-smoothstep(.005,.015,eye.y));
        float lower=(1.-smoothstep(-.004,-.001,eye.y))*smoothstep(-.014,-.004,eye.y);
        p.y+=(-.0086*upper+.00162*lower)*blink*thickness;
        p.z-=.0016*upper*blink*thickness;
        float opposite=sign(p.x)*(.00052+.00079*sin(clock*1.1));
        float brow=smoothstep(.006,.011,eye.y)*(1.-smoothstep(.018,.032,eye.y));
        p.y+=brow*thickness*(opposite+.00074*sin(1.84*clock)-.00083*blink);
        p.y-=.00119*exp(-pow((abs(p.x)-.023)*176.,2)-pow((p.y-1.568)*180.,2));
        p.y-=tension*(brow*thickness*.00155+upper*thickness*.00066);
        float lowerLip=(1.-smoothstep(.01,.027,abs(p.x)))*(1.-smoothstep(1.563,1.569,p.y));
        p.y-=.00072*lowerLip*(.5+.5*sin(2.91*clock));
    }
}
Surface sceneVS(InVertex v) {
    Surface o;
    float3 p=v.p,n=v.n;
    expression(p,v.kind);
    skin(p,n,v.joints,v.weights);
    bend(p,v);
    if(item.animation.z>1.5) {
        float age=item.animation.w;
        float3 away=normalize(p-float3(.0,.76,.0)+.00001);
        p+=age*age*(float3(0,.31,0)+away*(.11+.059*sin(p.y*53.)));
    }
    o.pos=mul(item.model,float4(p,1)).xyz;
    o.h=mul(item.animation.x>.5 ? f.mirrorProj:f.viewProj,float4(o.pos,1));
    o.normal=normalize(mul((float3x3)item.model,n));
    o.color=float3((v.rgb>>16)&255,(v.rgb>>8)&255,v.rgb&255)/255.;
    o.openness=(v.rgb>>24)/255.;
    o.kind=v.kind;o.uv=v.uv;o.rest=v.p;o.restNormal=v.n;
    return o;
}
struct ShadowVertex {
    float4 h:SV_Position;
    float2 uv:TEXCOORD0;
    nointerpolation uint kind:TEXCOORD1;
};
ShadowVertex shadowVS(InVertex v) {
    float3 p=v.p,n=v.n;
    expression(p,v.kind);
    skin(p,n,v.joints,v.weights);
    bend(p,v);
    ShadowVertex o;
    o.h=mul(item.animation.x>1.5?f.closeSun:f.sunProj,mul(item.model,float4(p,1)));
    o.uv=v.uv;o.kind=v.kind;
    return o;
}
float4 needles(float2 uv) {
    // Larger mips would mix unrelated islands of the twig atlas.
    float2 dx=ddx(uv),dy=ddy(uv);
    float footprint=max(length(dx),length(dy))*1024.;
    float limit=min(1.,23./max(footprint,.01));
    float4 twig=albedoMap.SampleGrad(wrapSampler,float3(uv,9),dx*limit,dy*limit);
    float axial=saturate((uv.y-.03)*2.36);
    float edge=abs(uv.x-.126)*9.4;
    float shape=smoothstep(.0,.18,axial)*(1.-smoothstep(.63,1.02,edge));
    clip(twig.a*shape-lerp(.38,.101,smoothstep(1,32,footprint)));
    return twig;
}
float4 frond(float2 uv,uint kind) {
    float layer=kind==44?14.:15.;
    float2 dx=ddx(uv),dy=ddy(uv);
    float footprint=max(length(dx),length(dy))*1024.;
    float bound=min(1.,15./max(.01,footprint));
    float4 leaf=albedoMap.SampleGrad(wrapSampler,float3(uv,layer),dx*bound,dy*bound);
    clip(leaf.a-lerp(.39,.178,smoothstep(2.,29.,footprint)));
    return leaf;
}
void shadowPS(ShadowVertex i) {
    if(i.kind==32)needles(i.uv);
    if(i.kind==44||i.kind==45)frond(i.uv,i.kind);
}
float coverShade(float3 p,float4 q) {
    float2 edge=max(abs(p.xz-q.xz)-float2(1.16,.34),0);
    return (1-.57*q.w*exp(-4*length(edge)-abs(p.y-q.y)*3));
}
struct Finish {
    float3 color;
    float3 normal;
    float occlusion;
    float roughness;
    float metal;
};
float3 unitOr(float3 v,float3 fallback) {
    return dot(v,v)<1.e-12?fallback:normalize(v);
}
// Rest-space triplanar detail across rounded or skinned surfaces. Project
// each normal through the deformed tangent frame before mixing directions.
void projectedLayer(float2 t,float2 dx,float2 dy,float3 px,float3 py,float layer,float amount,
                    inout float4 albedo,inout float4 detail,inout float3 bump) {
    if(amount<.004)return;
    float4 tint=albedoMap.SampleGrad(wrapSampler,float3(t,layer),dx,dy);
    float4 micro=reliefMap.SampleGrad(wrapSampler,float3(t,layer),dx,dy);
    albedo+=amount*tint;
    detail+=amount*micro;
    float handed=dx.x*dy.y-dy.x*dx.y<0?-1:1;
    float3 T=unitOr((px*dy.y-py*dx.y)*handed,float3(1,0,0));
    float3 B=unitOr((px*dy.x-py*dx.x)*handed,float3(0,0,1));
    bump+=amount*(T*(2.*micro.x-1.)+B*(2.*micro.y-1.));
}
Finish scanned(Surface i,float3 n,float wetness,float depth) {
    uint k=i.kind;
    if(k==42||k==43) {
        float3 tangent=0;
        float4 base=0,micro=0;
        projectedLayer(i.uv,ddx(i.uv),ddy(i.uv),ddx(i.pos),ddy(i.pos),
                       k==42?12.:13.,1.,base,micro,tangent);
        float3 dye=toDisplay(base.rgb);
        float gray=dot(dye,float3(.25,.66,.09));
        Finish stone;
        stone.color=max(.026,lerp(gray.xxx,dye,.384)*float3(.84,.934,1.015));
        stone.normal=unitOr(n+1.13*tangent,n);
        stone.occlusion=lerp(.25,1.,base.a);
        stone.roughness=clamp(micro.b*(1.-.57*wetness),.176,.87);
        stone.metal=0.;
        return stone;
    }
    if(k>=24 && k<=28) {
        Finish tissue;
        tissue.normal=n;tissue.color=i.color;tissue.metal=0;
        tissue.occlusion=1.;tissue.roughness=.4;
        if(k==24 && i.uv.x>.003) {
            // The original UV island follows the eyelids and lip topography.
            float4 pigment=0,relief=0;
            float3 ridge=0;
            projectedLayer(i.uv,ddx(i.uv),ddy(i.uv),ddx(i.pos),ddy(i.pos),10.,1.,pigment,relief,ridge);
            float3 dye=toDisplay(pigment.rgb);
            float3 surface=lerp(i.color,dye*1.044,.85);
            tissue.color=max(.035,surface+(dye*1.044-i.color)*.36);
            tissue.normal=normalize(n+ridge*.54);
        }
        return tissue;
    }
    bool cloth=k==17 || k==40, leather=k==16||k==22||k==31||k==30;
    bool rock=k==4||k==15||k==29||k==35||k==36||k==37;
    bool plate=k==33||k==3||k==2||k==6||k==13||k==20||k==18;
    float3 a=abs(normalize(i.restNormal));
    bool horizontal=a.y>=max(a.x,a.z);
    bool floor=k==0 && horizontal && (i.pos.y<.25 || abs(i.pos.y-3.60)<.03);
    bool wall=k==0 && !floor && i.pos.y>2.3;
    float slice=floor?1:wall?8:rock?2:plate?3:k==1?4:cloth?5:leather?6:k==5?7:0;
    float scale=floor?.337:wall?.384:rock?.193:plate?1.23:k==1?1.17:cloth?3.3:leather?2.55:k==5?.61:.405;
    if(k==40)scale=1.92;
    if(k==29)scale=2.36;
    if(k==35||k==36||k==37)scale=.469;
    if(k==30||k==31)scale=1.34;
    float3 q=i.rest;
    float2 uv=horizontal?q.xz:float2(a.x>a.z?q.z:q.x,-q.y);
    uv=uv*scale;
    // Object-space projection stays attached to rigid and deforming surfaces.
    // The derivatives recover a tangent frame for each projected face.
    float2 ux=ddx(uv),uy=ddy(uv);
    float3 px=ddx(i.pos),py=ddy(i.pos);
    float4 base=0,tex=0;
    float3 bump=0;
    float3 coord=i.rest*float3(1,-1,1)*scale;
    float3 dx=ddx(coord),dy=ddy(coord);
    if((cloth||leather||k==29||rock||k==1)&&depth<87.) {
        float3 weights=a*a;weights*=weights;
        weights/=max(.00001,dot(weights,1.));
        projectedLayer(coord.zy,dx.zy,dy.zy,px,py,slice,weights.x,base,tex,bump);
        projectedLayer(coord.xz,dx.xz,dy.xz,px,py,slice,weights.y,base,tex,bump);
        projectedLayer(coord.xy,dx.xy,dy.xy,px,py,slice,weights.z,base,tex,bump);
    } else {
        projectedLayer(uv,ux,uy,px,py,slice,1.,base,tex,bump);
    }
    // A second, rotated scale breaks the repeat on continuous concrete and rock.
    if((k==0 || rock) && depth<95.) {
        float phase=smoothstep(.23,.76,bandNoise(q.xz*.24+q.y*.29));
        float2x2 rot=float2x2(.473,-.56,.56,.473);
        float4 alt=albedoMap.SampleGrad(wrapSampler,float3(mul(rot,uv)+.412,slice),mul(rot,ux),mul(rot,uy));
        base=lerp(base,alt,.46*phase);
    }
    float3 perceptual=toDisplay(base.rgb);
    float lum=dot(float3(.23,.66,.11),perceptual);
    float avg=floor?.49:wall?.376:rock?.236:plate?.267:k==1?.52:cloth?.66:leather?.288:k==5?.302:.572;
    float gain=clamp((lum+.055)/(avg+.055),.34,1.86);
    Finish o;
    o.color=i.color*lerp(1.,gain,cloth?.88:leather?.56:plate?.57:.92);
    if(k==0||rock||k==1) o.color*=lerp(1.,perceptual/(lum+.015),k==1?.22:.36);
    o.occlusion=lerp(1.,base.a,leather?.38:.77);
    float strength=rock?1.1:plate?.82:k==1?.48:cloth?.85:leather?.46:.98;
    strength*=1.-.72*wetness;
    o.normal=normalize(n+strength*bump);
    o.roughness=clamp(tex.b*(1.-.55*wetness),.13,.94);
    o.metal=plate?tex.a*(k==3||k==20?.14:.84):k==1?.23:0;
    return o;
}
// A sealed room reflected behind streaked glass. Intersect a virtual
// ceiling and back wall along the eye ray for correct motion parallax.
float3 roomGlass(float3 p,float3 n,float3 v,float3 reflected,float3 tint,float streak,float depth) {
    bool side=abs(n.x)>.68;
    float2 anchor=float2(side?p.z:p.x,p.y);
    float2 slope=-float2(side?v.z:v.x,v.y)/max(.15,abs(dot(n,v)));
    float2 panel=anchor+slope*2.42;
    float3 inside=float3(.071,.102,.111);
    float bay=abs(frac(panel.x*.384)-.5);
    float ceiling=(6.45-p.y)/max(.003,slope.y);
    float2 above=float2(anchor.x+slope.x*ceiling,ceiling);
    float stripe=abs(frac(above.x/2.6)-.5);
    float fixture=(1.-smoothstep(.037,.067,abs(ceiling-1.06)))*(1.-smoothstep(.29,.33,stripe));
    float warm=step(tint.b,tint.r);
    float3 emission=lerp(float3(.64,.884,.965),float3(1.04,.71,.373),warm);
    float band=smoothstep(.51,.89,bandNoise(panel*float2(1.5,.76)));
    inside+=float3(.06,.081,.09)*band;
    inside*=.68+.32*smoothstep(.01,.024,bay);
    inside+=emission*(.054+.14*warm)*saturate((panel.y-4.)*.68);
    float pipes=abs(frac(panel.x/1.76-.08)-.5);
    inside*=1.-.47*(1.-smoothstep(.05,.065,pipes));
    float soffit=smoothstep(6.32,6.47,panel.y);
    inside=lerp(inside,float3(.123,.143,.133)+emission*(.043+.21*warm+.91*fixture),soffit);
    float runoff=bandNoise(anchor*float2(51.,1.32)+.1*sin(anchor.y*22.));
    float4 drops=grain4(anchor*147.);
    float dust=.52*streak+.31*runoff+.17*drops.x;
    float3 R=normalize(reflected+(drops.yzw-.5)*.064);
    float horizon=.035*bandNoise(R.xz*27.);
    float3 outside=lerp(float3(.053,.104,.091),toDisplay(radiance(R)),smoothstep(.17+horizon,.22+horizon,R.y));
    float mu=abs(dot(n,v));
    float blend=.187+.67*pow(1.-mu,3)+.113*runoff;
    float3 window=lerp(inside,outside,blend);
    window+=.189*smoothstep(.57,.82,dust);
    window+=.092*smoothstep(.74,.89,drops.z)*smoothstep(.41,.79,runoff)*(1.-smoothstep(7.,23.,depth));
    return window;
}
float3 illuminate(Surface i, bool mirror) {
    float3 p=i.pos;
    float3 eye=f.eyeTime.xyz;
    if(mirror) eye.y=2*f.screen.w-eye.y;
    float3 view=normalize(eye-p);
    float depth=length(eye-p);
    if(i.kind==44||i.kind==45) {
        float4 leaf=frond(i.uv,i.kind);
        float crowd=bandNoise(p.xz*1.62+p.y*.53);
        float3 reflectance=toDisplay(leaf.rgb)*float3(.744,.964,.808);
        float top=abs(dot(i.normal,f.sun.xyz));
        float open=visibility(p,normalize(i.normal)*sign(dot(i.normal,f.sun.xyz)));
        float3 green=lerp(reflectance,i.color,.27)*(.42+.45*crowd+.178*top+.11*open);
        green+=float3(.097,.105,.028)*pow(saturate(dot(f.sun.xyz,-view)),3)*open;
        green*=lerp(.42,1.,smoothstep(.006,.274,p.y));
        return fogAt(p,green,depth);
    }
    if(i.kind==32) {
        float4 sprig=needles(i.uv);
        float4 tex=reliefMap.Sample(wrapSampler,float3(i.uv,9));
        float light=.69+.24*tex.y+.18*tex.x;
        float3 needlesColor=lerp(i.color,toDisplay(sprig.rgb)*float3(.64,.79,.74),.43)*light;
        float thin=pow(saturate(dot(f.sun.xyz,-view)),4);
        needlesColor+=float3(.067,.082,.035)*thin;
        return fogAt(p,needlesColor*(.69+.31*visibility(p,float3(0,1,0))),depth);
    }
    float3 n=normalize(i.normal);
    n*=dot(n,view)<0?-1.:1.;
    float up=saturate(n.y);
    float2 plane=abs(n.y)>.66?i.rest.xz:float2(abs(n.x)>.68?i.rest.z:i.rest.x,i.rest.y);
    if(item.animation.y==1||item.animation.y==2)
        plane=i.rest.xy+float2(.71,-.26)*i.rest.z;
    float2 key=plane+float2(i.rest.x+i.rest.z,i.rest.y)*.17;
    float4 fine=grain4(key*48.);
    float4 flake=grain4(key*8.);
    float4 rock=grain4(key*.61);
    float patch=bandNoise(key*1.09);
    float large=bandNoise(float2(plane.x*6.8,plane.y*.48)+i.rest.xz*.08);
    float dark=indoor(p);
    float shadow=visibility(p,n);
    float ripple=0;
    if(up>.92 && p.y<.05 && i.kind==0) {
        float wet=bandNoise(p.xz*.69+.35*rock.xy)+.092*flake.y+.032*fine.x;
        ripple=.08+.92*smoothstep(.50,.66,wet);
    }
    float rain=(1.-dark)*(.18+.48*up);
    float soaked=max(max(rain,ripple),1.-smoothstep(.02,.56,p.y-f.screen.z+.13*patch));
    Finish mat=scanned(i,n,soaked,depth);
    float3 c=mat.color;
    float emissive=0,surfaceAO=1;
    float rough=mat.roughness;
    if(i.kind==0) {
        float runoff=smoothstep(.42,.74,large*.66+rock.z*.34);
        float2 seam=abs(frac(plane/float2(3.6,2.35)+.5)-.5);
        float joint=(1-smoothstep(.0006,.004,min(seam.x,seam.y)))*(1-smoothstep(13,33,depth));
        c*=1-joint*.43;
        c*=1-.30*runoff*(1-up);
        float stain=(1-smoothstep(.11,1.25,p.y+.63*(patch-.5)))*(1-up);
        c=lerp(c,float3(.136,.166,.115)+.094*flake.g,.7*stain);
        if(p.y<.05 && up>.92)c*=.73+.25*patch;
        if(abs(p.y-3.6)<.04 && up>.7) {
            c*=float3(.63,.685,.733)*(.72+.32*patch);
            rough=lerp(rough,.23,smoothstep(.34,.73,patch));
        }
    } else if(i.kind==1||i.kind==2||i.kind==6||i.kind==13||i.kind==18||i.kind==20||i.kind==3){
        float rust=smoothstep(.55,.758,large*.46+flake.g*.32+fine.b*.22);
        if(i.kind==1) {
            float salt=bandNoise(float2(p.x*5.17+p.z*3.83,p.y*7.66)+.17*flake.xy);
            float pits=smoothstep(.58,.79,salt*.41+fine.a*.33+flake.y*.26);
            float coat=smoothstep(.22,.71,salt*.37+large*.21+patch*.42);
            c=lerp(i.color*.87,c,.19+.58*coat);
            float abrasion=max(pits,smoothstep(.58,.81,up*.31+fine.a*.25+flake.x*.44));
            c=lerp(c,float3(.226,.109,.061),.76*rust);
            c=lerp(c,float3(.58,.557,.482)*(.53+.54*flake.r),abrasion);
            mat.metal=lerp(.14,.81,abrasion);
            rough=.32+.35*rust-.17*abrasion;
            mat.normal=normalize(mat.normal+.169*(fine.rgb-.5)*pits);
        } else c=lerp(c,float3(.42,.211,.126),rust*.4);
        if(i.kind==13){
            float2 grid=abs(frac(plane*float2(19.,8.4))-.5);
            c*=.43+.58*smoothstep(.26,.45,max(grid.x,grid.y));
        }
        if(i.kind==18)c*=lerp(.24,1.,step(.5,frac((p.y+p.x*.4+p.z*.5)*3.6)));
    } else if(i.kind==4 || i.kind==15 || i.kind==42 || i.kind==43) {
        float tm=bandNoise(p.xz*.09+p.y*.14+flake.xy*.025);
        float bands=bandNoise(float2(plane.x*.51,plane.y*2.83+.21*plane.x+tm*2.));
        float cut=bandNoise(i.rest.xz*float2(.24,.38)+float2(i.rest.y*.47,-.12*i.rest.y));
        float grit=abs(2*grain4(plane*2.27).z-1);
        c*=(.24+tm*.71+.35*bands)*(.68+.64*cut+.15*grit);
        mat.normal=normalize(mat.normal+(.135+.17*cut)*(flake.rgb-.5));
        // A second triplanar sample traces steep striations across whole
        // shelves. Keep green growth on exposed ledges above the tide.
        float moss=smoothstep(.42,.91,up*.39+.36*cut+.25*patch+.16*tm)
                   *smoothstep(-.07,.76,p.y-f.screen.z+.23*cut);
        if(depth<98. && (i.kind==4 || i.kind>=42)) {
            float3 coord=float3(p.x,-p.y,p.z)*float3(.305,.172,.305);
            coord.x+=coord.y*.213;
            float3 weights=n*n;weights*=weights;
            weights/=max(1.e-4,dot(weights,1.));
            float4 surface=0,grain=0;
            float3 ridge=0,px=ddx(p),py=ddy(p),dx=ddx(coord),dy=ddy(coord);
            projectedLayer(coord.zy,dx.zy,dy.zy,px,py,11.,weights.x,surface,grain,ridge);
            projectedLayer(coord.xz,dx.xz,dy.xz,px,py,11.,weights.y,surface,grain,ridge);
            projectedLayer(coord.xy,dx.xy,dy.xy,px,py,11.,weights.z,surface,grain,ridge);
            float3 hue=toDisplay(surface.rgb);
            float valley=smoothstep(.28,.57,dot(hue,float3(.29,.59,.12)));
            float ridgeMix=(1.-smoothstep(71.,98.,depth))*(i.kind==4?.78:.21+.37*moss);
            c*=lerp(1.,.43+1.17*valley,ridgeMix);
            mat.normal=unitOr(mat.normal+1.03*ridgeMix*ridge,mat.normal);
            mat.occlusion*=1.-ridgeMix*(1.-surface.a);
            moss*=.25+.75*smoothstep(.3,.49,hue.g);
            rough=lerp(rough,grain.z*.78,ridgeMix*.68);
        }
        c=lerp(c,c*float3(.93,1.105,.72),moss);
        float waterMark=smoothstep(-.16,1.28,p.y-f.screen.z+cut*.64);
        c*=.49+.51*waterMark;
        rough=lerp(.19,rough,waterMark);
        float snow=smoothstep(50,71,p.y+21*(tm-.5))*smoothstep(.49,.89,n.y+tm*.22);
        c=lerp(c,float3(.695,.754,.78),snow);
    } else if(i.kind==5 || i.kind==9) {
        c*=(.69+.61*flake.r)*(.74+.41*patch);
        rough=.75;
    } else if(i.kind==46) {
        float pulse=.5+.5*cos(f.eyeTime.w*(f.beacon.w==4.?9.1:3.6));
        float3 signal=f.beacon.w==2.?float3(.23,1.,.96):f.beacon.w==3.?float3(1.,.41,.097):
                      f.beacon.w==4.?float3(1.,.28,.095):float3(.95,.87,.63);
        c=f.beacon.w>0.?signal*(1.25+.94*pulse):float3(.197,.234,.21);
        emissive=f.beacon.w>0.?1.:.133;
        rough=.28;
    } else if(i.kind==7||i.kind==8||i.kind==23){
        c=i.color;
        if(i.kind==8)c=lerp(c,float3(.33,.91,.86),f.state.x);
        emissive=i.kind==23?1.0+.18*sin(f.eyeTime.w*4):1.;
        if(item.animation.y==3 && item.animation.w>=1.) {
            c=float3(.21,1.,.79);
            if(item.animation.w==2.)emissive=.045;
            if(item.animation.w==3.)emissive=.66+.34*cos(f.eyeTime.w*20.944);
        }
    } else if(i.kind==29) {
        float3 q=i.rest;
        float axis=length(float2(q.x*.76,q.z-.045));
        float rings=axis*187.+q.y*254.+4.51*patch+.66*sin(q.y*107.+q.x*63.);
        float striae=sin(rings+.35*sin(rings*3.1))*.5+.5;
        float growth=grain4(float2(axis*385.+q.y*18.,rings*2.8)).g;
        float scar=smoothstep(.46,.75,patch)*smoothstep(.55,.78,flake.g);
        float flint=smoothstep(.24,.82,.48*flake.r+.52*patch);
        float2 along=float2(atan2(q.z+.14,q.y-1.591)*11.4,q.x*119.);
        float4 pits=grain4(along*3.74+fine.rg*.21);
        float stain=bandNoise(along*.53+fine.rg*.123);
        float worn=smoothstep(.46,.77,.47*stain+.31*fine.g+.22*growth);
        c=lerp(c,i.color,.65)*(.789+.123*striae+.234*flint+.32*(growth-.5));
        c*=lerp(float3(.79,.66,.51),float3(1.09,1.085,1.07),smoothstep(.16,.69,stain));
        float pit=smoothstep(.57,.83,pits.b)*smoothstep(.61,.78,pits.a)*worn;
        c*=1.-.87*pit;
        float stripe=0;
        if(q.y>1.53 && abs(q.x)<.131 && q.z<.119) {
            float width=.008+.018*smoothstep(1.62,1.796,q.y);
            float offset=.0026*sin(24.*q.z)+.0041*(stain-.5)+.0013*(pits.b-.5);
            float mid=abs(q.x+offset);
            stripe=(1.-smoothstep(width*.65,width*1.11,mid))*smoothstep(1.586,1.666,q.y);
            c*=1.-.22*(1.-smoothstep(width,2.21*width,mid));
            c=lerp(c,float3(.064,.054,.042)*(.82+.39*stain+.35*growth),stripe*(1.-.12*pit));
            float fleck=smoothstep(.72,.95,pits.r)*smoothstep(.62,.76,stain);
            c+=float3(.267,.25,.21)*fleck;
        }
        c=lerp(c,float3(.252,.194,.132),scar*.49*(1.-stripe));
        c+=float3(.05,.088,.12)*pow(1.-saturate(dot(n,view)),2.);
        mat.normal=normalize(n+(mat.normal-n)*.66+(fine.rga-.5)*.212+(pits.gbr-.5)*(.11+.53*pit));
        mat.occlusion=lerp(1.,mat.occlusion,.27);
        rough=.171+.176*patch+.111*growth+.129*pit;
    } else if(i.kind==30||i.kind==31) {
        float2 ridgeUV=plane*float2(129.,54.)+flake.zx*1.61;
        float tissue=bandNoise(ridgeUV);
        float grains=grain4(plane*541.).g;
        float fleck=smoothstep(.625,.85,flake.r*.47+fine.b*.26+tissue*.27);
        c=lerp(c,i.color,.69)*(.36+.62*rock.a+.36*flake.x+.41*tissue+.11*grains);
        c+=float3(.32,.28,.19)*fleck*(.49+.51*patch);
        c+=i.kind==31?float3(.024,.017,.009)*smoothstep(.4,.7,tissue):float3(.003,.025,.024);
        mat.normal=normalize(mat.normal+(grain4(ridgeUV).rgb-.5)*.28+(fine.rgb-.5)*.19);
        mat.occlusion*=.79+.21*patch;
        rough=.18+.24*flake.b+.092*grains;
        if(i.kind==30&&i.uv.x>.024) {
            // Veins run down the membrane between the rays. The free edge
            // is thinner and warmer, reaching further up at each torn bay.
            float2 st=float2((i.uv.x-.04)*14./.94,i.uv.y);
            float4 veil=grain4(st*float2(11.,60.)+fine.rg*.2);
            float4 mottled=grain4(st*float2(29.,87.));
            float thin=smoothstep(.49,.92,st.y+.15*veil.g+.122*sin(st.x*5.2));
            float edgeColor=smoothstep(.77,.997,st.y+.047*veil.y+.017*flake.r);
            float vein=abs(frac(st.x+.056*veil.x+.014*mottled.z)-.5);
            float glow=smoothstep(.385,.49,vein);
            float pepper=smoothstep(.58,.79,mottled.w)*smoothstep(.37,.77,veil.g);
            float3 ink=lerp(float3(.127,.213,.205),float3(.182,.342,.324),veil.y);
            c=lerp(ink,float3(.469,.237,.148),thin*.8);
            c=lerp(c,float3(.64,.282,.173),edgeColor*.87);
            c+=float3(.237,.15,.083)*(glow+.33*pepper+.36*thin*veil.r);
            c*=.8+.32*veil.w+.252*mottled.b-.55*pepper;
            mat.normal=normalize(n+.16*(mottled.rgb-.5)+.216*(veil.gbr-.5));
            mat.occlusion=lerp(.74,.98,thin);
            rough=.18+.26*veil.x;
        }
    } else if(i.kind==24) {
        float lowerNeck=(1.-smoothstep(1.552,1.584,i.rest.y))*smoothstep(-.115,-.098,i.rest.z);
        c=lerp(c,float3(.456,.305,.236)*(.89+.16*flake.y),lowerNeck);
        float2 lip=float2(i.rest.x/.030,(i.rest.y-1.568)/.0101);
        float lips=(1-smoothstep(.57,1.07,length(lip)))*(1.-smoothstep(-.154,-.145,i.rest.z));
        float2 eyeDelta=float2(abs(i.rest.x)-.031,i.rest.y-1.637);
        float orbit=exp(-dot(eyeDelta/float2(.025,.013),eyeDelta/float2(.025,.013)));
        float cheek=smoothstep(.025,.064,abs(i.rest.x))*(1.-smoothstep(.025,.055,abs(i.rest.y-1.616)));
        c=lerp(c,float3(.445,.197,.172),lips*.34);
        float2 alar=float2(abs(i.rest.x)-.0108,i.rest.y-1.5915);
        float nostril=1.-smoothstep(.28,1.04,length(alar/float2(.0055,.00295)));
        c*=1.-.47*nostril*(1.-smoothstep(-.166,-.152,i.rest.z));
        float2 uv=(i.rest.xy+float2(.48,-.31)*i.rest.z)*float2(1220,1460);
        float4 pore=grain4(uv);
        c*=.91+.097*pore.g+.11*grain4(uv*.19).x;
        float fleck=smoothstep(.73,.94,grain4(uv*.43).b)*smoothstep(.48,.79,pore.r);
        c*=1.-.47*fleck*cheek;
        c*=1.+.07*cheek-.061*orbit+.084*(fine.r-.5);
        float pigment=bandNoise(uv*.024);
        c*=lerp(float3(.926,.896,.86),float3(1.079,1.042,1.038),pigment);
        float grain=grain4(float2(i.rest.x*770.+i.rest.z*278.,i.rest.y*69.)).x;
        c*=1.+.26*(grain-.5)*lips;
        float2 philtrum=float2(i.rest.x/.0044,(i.rest.y-1.584)*228.);
        c*=1.-.103*exp(-dot(philtrum,philtrum));
        mat.occlusion=1.;
        // Use continuous head space, including at the side of the face.
        mat.normal=normalize(mat.normal+(pore.xyz-.5)*.087);
        float jaw=smoothstep(.036,.073,abs(i.rest.x))*(1-smoothstep(1.583,1.643,i.rest.y));
        c*=1.-jaw*.082;
        c*=float3(1.037,.967,.91);
        float temple=smoothstep(1.646,1.697,i.rest.y)*(1.-smoothstep(-.101,-.03,i.rest.z));
        float ridge=exp(-pow(i.rest.x*93.,2.))*smoothstep(1.592,1.623,i.rest.y);
        float polish=saturate(.36*temple+.49*ridge+.25*cheek);
        rough=.394-.128*lips-.194*polish+.083*pore.y;
        // Light wraps around the orbital rim but the lashes shade the lids.
        float socket=exp(-pow(eyeDelta.x*56.,2)-pow((eyeDelta.y-.003)*315.,2));
        float cheekBone=exp(-pow((abs(i.rest.x)-.044)*34.,2)-pow((i.rest.y-1.615)*79.,2));
        float hollow=exp(-pow((abs(i.rest.x)-.055)*58.,2)-pow((i.rest.y-1.584)*56.,2));
        c*=1.-.091*socket+.064*cheekBone-.043*hollow;
        // Thin areas over bone reflect more of the cool sky. The mouth,
        // cheeks and nasal wings retain a warmer diffuse response.
        float heat=saturate(.41*cheekBone+.62*lips+.29*exp(-dot(alar,alar)*5900.));
        c*=lerp(float3(.986,1.,1.013),float3(1.116,.942,.901),heat);
        float bx=saturate((abs(i.rest.x)-.0116)/.0463);
        float browY=1.6447+.0056*sin(bx*2.42)-.0062*pow(bx,4.);
        float brow=(1.-smoothstep(.004,.008,abs(abs(i.rest.x)-.035)-.017))*
            exp(-pow((i.rest.y-browY)/(.0028-.0012*bx),2.))*(1.-smoothstep(-.12,-.09,i.rest.z));
        c*=1.-.32*brow;
    } else if(i.kind>=25 && i.kind<=28) {
        c=i.color;
        mat.normal=n;mat.occlusion=1.;rough=i.kind==25?.52:.23;
        if(i.kind==25) {
            float fiber=grain4(float2(i.rest.x*1860.,(i.rest.y+i.rest.z)*174.)).x;
            rough=.42+.31*fiber;
            c*=.76+.41*fiber;
            mat.normal=normalize(n+(fine.gbr-.5)*.091);
            mat.occlusion=.81;
            if(i.uv.x>.04) {
                float2 root=float2(atan2(i.rest.x,-i.rest.z-.046)*95.,i.rest.y*1350.);
                float4 stubble=grain4(root);
                float fade=smoothstep(.032,.85,i.uv.x+stubble.z*.29-.144-.21*i.uv.y);
                float3 scalp=float3(.537,.356,.265)*(.86+.28*stubble.x);
                float3 strand=float3(.127,.081,.056)*(.50+.69*stubble.w);
                c=lerp(scalp,strand,fade);
                rough=.54+.19*stubble.y;
                mat.normal=normalize(n+.137*(stubble.rgb-.5)*fade);
            }
        }
        if(item.animation.y==1&&i.kind==27) {
            float2 delta=float2(abs(i.rest.x)-.0312,i.rest.y-1.6342);
            float iris=length(delta);
            float spoke=grain4(float2(atan2(delta.y,delta.x)*25.,iris*214.)).y;
            c*=.88+.63*spoke;
            c*=1.-.73*smoothstep(.0046,.0061,iris);
            c+=float3(.111,.09,.082)*smoothstep(.0002,.0045,delta.y);
            rough=.126;
        }
        if(item.animation.y==2&&i.kind==27) {
            rough=.107;
            mat.normal=normalize(n+.022*(fine.rgb-.5));
        }
        if(i.kind==28)emissive=item.animation.y==2?.52:.815;
    } else if(i.kind==35||i.kind==36||i.kind==37) {
        float3 q=i.rest;
        float fall=bandNoise(float2(q.x*.45+q.z*1.29,q.y*.3)+.2*flake.rg);
        float salt=bandNoise(float2(q.z*3.5,q.y*.75)+q.x*.79);
        float crust=smoothstep(.28,.79,fall*.68+salt*.32);
        float moss=smoothstep(.46,.77,.49*fall+.24*patch+.21*up+.18*flake.b);
        if(i.kind==36)moss=.95;
        c=lerp(i.color,c,.74)*(.53+.77*crust+.16*fine.g);
        float3 lichen=lerp(float3(.067,.117,.068),float3(.374,.362,.145),.49*patch+.51*flake.b);
        c=lerp(c,lichen,moss*.92);
        mat.normal=normalize(mat.normal+.26*(fine.gra-.5));
        rough=.19+.38*patch+.23*moss;
        if(i.kind==37)c*=.48+.25*up;
    } else if(i.kind==38) {
        c=float3(1.26,.734,.302)*(.934+.066*sin(4.11*f.eyeTime.w+.8*i.rest.z));
        emissive=1.;
    } else if(i.kind==33) {
        float wear=smoothstep(.63,.86,flake.y*.58+fine.r*.42);
        c=lerp(i.color,c,.37);
        c*=.87+large*.17+fine.g*.06;
        c=lerp(c,float3(.52,.5,.46),wear);
        mat.metal=lerp(.065,.81,wear);
        rough=.49-.17*soaked+.1*large;
    } else if(i.kind==34) {
        c=i.color*(.85+fine.r*.16);
        rough=.59;
        mat.metal=.02;
        mat.normal=n;
    } else if(i.kind==10)rough=.16;
    c*=1.-soaked*.105;
    if(i.kind==40) {
        // Rain-dark waxed canvas. Low frequencies stain the folds and the
        // specular weave comes through most strongly at the bent seams.
        float3 clothPoint=float3(i.rest.x,i.rest.y,i.rest.z);
        float2 coarse=float2(clothPoint.x+.52*clothPoint.z,clothPoint.y-.36*clothPoint.z);
        float4 rub=grain4(coarse*float2(38.,91.)+flake.zy);
        float4 fiber=grain4(coarse*float2(351.,571.));
        float worn=smoothstep(.43,.82,rub.x*.47+fine.z*.33+fiber.w*.20);
        float wash=smoothstep(.18,.80,fine.x*.22+flake.b*.49+.29*large);
        float wetCloth=saturate(rain+.52*wash+.21*(1-i.openness));
        float roughEdge=smoothstep(.55,.86,.47*patch+.3*worn+.23*fiber.x);
        c=lerp(c,i.color,.56)*(.66+.42*wash+.30*rub.z+.18*(fiber.x-.5));
        c=lerp(c,float3(.578,.374,.253),.62*worn);
        c+=float3(.211,.182,.118)*roughEdge;
        c*=1.-wetCloth*.173;
        float indent=(.12+.21*wetCloth);
        mat.normal=normalize(mat.normal+indent*(rub.bgr-.5)+.112*(fiber.abr-.5));
        rough=.486+.19*rub.b-.284*wetCloth+.068*fiber.g;
        mat.metal=0;
    } else if(i.kind==41) {
        float salts=bandNoise(i.rest.zy*27.+i.rest.x*19.);
        c=lerp(i.color*.85,i.color*1.13,salts);
        c*=1.-.38*smoothstep(.59,.82,flake.x*.29+fine.z*.48+.23*salts);
        mat.normal=normalize(n+.088*(fine.gba-.5));
        mat.occlusion=1.;
        rough=.185+.163*salts;
        mat.metal=.113;
    }
    if(i.kind==17) {
        // Layered cloth has a fine cross-weave, with larger pressure folds
        // around the shoulders, belt, knees and elbows.
        float2 clothUV=plane*float2(9.5,37.5);
        float crease=bandNoise(clothUV+sin(plane.y*14.+plane.x*21.)*1.23);
        float micro=grain4(plane*672.).x;
        float abrasion=smoothstep(.593,.78,crease*.5+fine.b*.31+micro*.19);
        c*=.57+.57*crease+.22*micro+.14*patch;
        c+=float3(.207,.177,.132)*abrasion;
        mat.normal=normalize(mat.normal+.24*(grain4(clothUV*2).xyz-.5)+.092*(fine.rgb-.5));
        rough=.496+.23*micro+.107*crease-.139*soaked;
    }
    // Camera-dependent glints follow individual drops in bind space. Fade
    // sub-pixel beads into the material's microsurface instead of twinkling.
    float rainSpec=0;
    if((item.animation.y==1||item.animation.y==2) && depth<5. &&
       (i.kind==24||i.kind==29||i.kind==30||i.kind==31||i.kind==40||i.kind==41)) {
        float3 face=abs(normalize(i.restNormal));
        float2 uv=face.y>max(face.x,face.z)?i.rest.xz:face.x>face.z?i.rest.zy:i.rest.xy;
        float2 patchUV=uv*(i.kind==24?141.:78.);
        float pixelSize=max(length(ddx(patchUV)),length(ddy(patchUV)));
        float4 k=grain4(floor(patchUV)+14.);
        float2 beadOffset=frac(patchUV)-(.23+.54*k.xy);
        beadOffset.y*=.58+.42*k.z;
        float size=.039+.105*k.w;
        float2 v=beadOffset/size;
        float d=dot(v,v);
        float drop=(1.-smoothstep(.48,1.12,d))*(1.-smoothstep(.09,.50,pixelSize));
        drop*=step(i.kind==24?.58:.37,k.b)*(.19+.59*k.w);
        float3 tangent=unitOr(cross(float3(0,1,0),mat.normal),float3(1,0,0));
        float3 bitangent=cross(mat.normal,tangent);
        float3 waterN=normalize(mat.normal+(tangent*v.x+bitangent*v.y)*.87);
        float glint=saturate(dot(waterN,normalize(view+float3(.24,.96,-.125))));
        rainSpec=drop*(.006+.316*pow(glint,49.));
        mat.normal=normalize(lerp(mat.normal,waterN,drop));
        c*=1.-drop*.112;
        rough=lerp(rough,.096,drop);
    }
    float3 N=mat.normal;
    float3 L=f.sun.xyz;
    float3 H=normalize(L+view);
    float nv=max(.05,saturate(dot(N,view)));
    float nl=saturate(dot(N,L));
    float nh=saturate(dot(N,H));
    float vh=saturate(dot(view,H));
    float3 R=reflect(-view,N);
    float3 base=toLinear(c);
    float metal=mat.metal;
    float3 F0=lerp(float3(.036,.036,.036),base,metal);
    float3 F=F0+(1-F0)*pow(1-vh,5);
    float a2=max(.006,rough*rough*rough*rough);
    float d=nh*nh*(a2-1)+1;
    float D=a2/(3.14159*d*d);
    float k=(rough+1)*(rough+1)*.125;
    float G=(nv/(nv*(1-k)+k))*(nl/(nl*(1-k)+k));
    float3 ggx=D*G*F/max(.001,4*nl*nv);
    float3 environment=lerp(float3(.092,.118,.127),float3(.56,.66,.725),saturate(N.y*.54+.46));
    float occluded=lerp(1.,.257,dark);
    float3 sunLight=light*lerp(.243,.12,dark)*shadow*nl;
    float3 skyColor=lerp(float3(.054,.073,.079),radiance(R),smoothstep(-.14,.32,R.y));
    float fr=pow(1.-nv,4);
    float3 indirectSpec=skyColor*(F0+(1-F0)*fr)*(1-.82*rough)*(.42+.58*soaked);
    float3 linearLight=base*(1.-metal*.64)*(environment*occluded+sunLight)
                     +indirectSpec*occluded+ggx*sunLight;
    if(item.animation.y==1||item.animation.y==2) {
        // Broad, overcast backlight along wet silhouettes. Softer on fabric
        // than polished nacre. Use the environment in every camera.
        float reflectance=i.kind==29?.42:i.kind==31||i.kind==30?.294:i.kind==24?.14:.124;
        float skyExposure=pow(saturate(dot(N,normalize(float3(.79,.48,-.32)))),3.);
        linearLight+=reflectance*float3(.66,.77,.88)*(.32*skyExposure+.64*fr)*occluded;
        if(i.kind==29)linearLight+=base*(.041+.162*up)*occluded;
        if(i.kind==30&&i.uv.x>.024)linearLight+=base*float3(.55,.37,.24)*pow(i.uv.y,3.)*occluded;
        float3 skylight=normalize(float3(.65,.70,.40));
        float keyLight=saturate(dot(N,skylight));
        float3 window=normalize(view+skylight);
        float nhKey=saturate(dot(N,window));
        // Softbox approximation to the broad break in the cloud layer.
        float rimLight=pow(nhKey,lerp(94.,9.,rough));
        float fabric=i.kind==40?.68:1.;
        float response=i.kind==24?.105:i.kind==27?.32:i.kind==26?.064:
                       i.kind==29?.31:i.kind==30||i.kind==31?.173:i.kind==40?.09:.061;
        linearLight*=lerp(.70,1.17,keyLight);
        linearLight+=float3(.84,.903,1.)*occluded*(response*rimLight*fabric*(1.-.42*rough)+rainSpec);
        if(i.kind==27||i.kind==26) {
            float sheen=smoothstep(.24,.48,R.y)*(1.-smoothstep(.76,.96,R.y));
            linearLight+=float3(.072,.096,.128)*sheen*(.51+.49*R.x);
        }
    }
    if(i.kind==24) {
        float wrap=saturate((dot(N,L)+.46)/1.46);
        linearLight+=base*float3(.112,.044,.019)*saturate(1.-nl);
        linearLight+=base*float3(.139,.106,.072)*wrap*occluded;
        // Broad grazing lobe from wet skin, concentrated along the ridge
        // of the nose, cheekbones and forehead. Protect the lower eyelid.
        float3 over=normalize(float3(.395,.89,-.224));
        float lobe=pow(saturate(dot(N,normalize(over+view))),42.);
        linearLight+=float3(.139,.128,.106)*lobe*occluded*saturate(1.-rough);
        float broad=saturate(.49+.51*normalize(.73*n+.27*N).y);
        float3 scatter=base*float3(.105,.07,.036)*(.23+.79*broad)*occluded;
        linearLight=linearLight*lerp(.76,1.114,smoothstep(-.18,.86,N.y))+scatter;
    }
    if(item.animation.y==1&&i.kind==26) {
        float d=abs(abs(i.rest.x)-.0312);
        linearLight*=1.-.43*smoothstep(1.6333,1.63785,i.rest.y);
        linearLight*=float3(1.26,1.21,1.17)*lerp(.53,1.,1.-smoothstep(.004,.014,d));
    }
    // Nearby seams and scales shield the diffuse sky even when the
    // moving silhouette is smaller than a sun-shadow texel.
    float contact=lerp(1.,i.openness,i.kind==24?.55:.92);
    float3 surf=toDisplay(linearLight*mat.occlusion*contact);
    float wet=saturate(up*.83+.035);
    if(i.kind==10)surf=lerp(surf,toDisplay(skyColor)*(.62+large*.14),.5+fr*.41);
    if(i.kind==39)surf=roomGlass(p,n,view,R,i.color,large,depth);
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
            float3 ref=toDisplay(reflectionMap.SampleLevel(clampSampler,uv+delta,0).rgb);
            surf=lerp(surf,ref*.94,saturate(ripple*(.39+.66*fr)));
            surf+=.22*impact*ripple;
        }
    }
    surf*=surfaceAO;
    surf+=lamps(p)*(.18+.26*wet)*(.46+c);
    if(p.x < -32 && i.kind!=38) {
        float corridor=abs(p.z-6.6);
        float z=abs(corridor-3.03);
        float inner=exp(-.35*z*z-.12*abs(p.x+42.7)-.37*abs(p.y-5.24));
        float side=abs(frac((corridor-6.62)/4.82)-.5)*4.82;
        float tier=abs(frac((p.y-3.36)*.244)-.5)*4.1;
        float halo=exp(-.82*side*side-.77*tier*tier-.5*abs(p.x+38.51))*smoothstep(5.,8.,corridor);
        surf+=float3(.78,.361,.113)*(inner+.78*halo)*(.32+c);
    }
    if(item.animation.y==3) {
        float3 spill=item.animation.w>=1.?float3(.001,.031,.026):float3(.044,.018,.002);
        surf+=spill*(.8+.2*sin(f.eyeTime.w*4));
    }
    if(f.beacon.w>0. && p.y>3.51 && abs(p.x-f.beacon.x)<4 && abs(p.z-f.beacon.z)<4) {
        float3 d=p-f.beacon.xyz;
        float rim=abs(length(d.xz)-2.08);
        float3 spill=f.beacon.w==2.?float3(.083,.88,.83):f.beacon.w==3.?float3(1.,.33,.07):
                     f.beacon.w==4.?float3(1.,.15,.06):float3(.91,.81,.56);
        float glow=exp(-7.*rim-4.*abs(d.y))+.94*exp(-2.94*length(d));
        surf+=spill*glow*(.171+.067*cos(f.eyeTime.w*(f.beacon.w==4.?9.1:3.6)))*(.61+wet*.39);
    }
    surf=lerp(surf,c*(1.2+.13*emissive),saturate(emissive));
    bool hunter=item.animation.y==1 || item.animation.y==2;
    bool local=item.animation.z<0;
    if(hunter) {
        // A real light sweeps the visible material. Depth testing keeps it
        // off hidden opponents and the effect is absent on a lost track.
        float edge=pow(1.-nv,2.25);
        float progress=f.interaction.x;
        if(item.animation.y==2 && progress>.002) {
            float along=i.rest.y/1.86;
            float lightBand=exp(-abs(along-progress)*37.);
            float traced=smoothstep(along-.032,along+.02,progress);
            float strength=smoothstep(.0,.12,progress);
            float3 corona=float3(.312,.879,.905);
            surf+=corona*(.38*lightBand+traced*(.11+.23*edge))*strength;
            if(local)surf+=corona*(.22+.21*edge)*progress*progress;
        } else if(item.animation.y==1 && progress>.002) {
            float sensor=saturate((i.rest.y-.739)*21.)*(1.-smoothstep(.929,1.06,i.rest.y));
            float nearby=exp(-length(float2(abs(i.rest.x)-.067,i.rest.y-1.632))*41.);
            float signal=progress*(.63+.37*sin(progress*24.));
            surf+=float3(.266,.787,.859)*signal*(nearby+sensor*(.33+.63*edge));
        }
        if(item.animation.y==2 && (local?f.interaction.y:f.state.w)>.5) {
            float sheen=.5+.5*sin(i.rest.y*19.+f.eyeTime.w*6.);
            surf=lerp(surf,float3(.24,.58,.56),.26)+float3(.39,.79,.76)*edge*(.71+.43*sheen);
        }
        float grace=local?f.interaction.z:f.interaction.w;
        if(grace>0.) {
            float pulse=.5+.5*sin(grace*48.);
            float3 halo=item.animation.y==1?float3(.21,.83,.85):float3(1.,.61,.24);
            surf+=halo*(edge*(.19+.23*pulse)+.04)*smoothstep(0.,.09,grace);
        }
        if(item.animation.z>1.5) {
            // The silhouette pulls apart from the feet up at the original
            // point of contact. Use a stable bind-space field on both GPUs.
            float age=item.animation.w;
            float2 flowUV=i.rest.xy+float2(-.561,.239)*i.rest.z;
            float4 cell=grain4(flowUV*149.+2.87*grain4(flowUV*39.).rg);
            float keep=i.rest.y*.46+.23*cell.y+.125*flake.x+.14*cell.x-age*1.38;
            clip(keep);
            float3 light=item.animation.y==1?float3(.337,1.,1.09):float3(1.,.662,.238);
            float rim=exp(-keep*8.6);
            surf=surf*.68+light*(.083+.409*edge+.83*rim+.127*cell.b);
        }
    }
    return fogAt(p,surf,depth);
}
float4 scenePS(Surface i):SV_Target {
    if(item.animation.z<0 && item.animation.z>-1.5 && (i.rest.y>1.29 || (i.rest.y>1.0 && abs(i.rest.x)<.21)))discard;
    return float4(toLinear(sceneTint(illuminate(i,false),i.h.xy/f.screen.xy)),1);
}
float4 mirrorPS(Surface i):SV_Target {
    clip(i.pos.y-f.screen.w-.012);
    return float4(toLinear(illuminate(i,true)),1);
}
