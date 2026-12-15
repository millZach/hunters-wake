// Probe the saved opaque depth on a short ray above the stream. Reject
// steps that leap across a foreground branch. There is a smooth handoff
// to reflected cloud and bank colours at the screen edge and at distance.
float3 creekReflection(float3 p,float3 ray,float depth,float3 fallback) {
    if(depth>=36. || ray.y<-.36)return fallback;
    float4 seed=mul(f.viewProj,float4(p,1.));
    float4 stepH=mul(f.viewProj,float4(ray,0.));
    float prior=0.;
    float travel=.16;
    [loop] for(int k=0;k<10;k++) {
        float4 h=seed+stepH*travel;
        if(h.w<.061)break;
        float2 uv=h.xy/h.w*.5+.5;
        if(any(uv<0.)||any(uv>1.))break;
        float gap=h.w-linearDepth(bedDepth.SampleLevel(pointSampler,uv,0));
        if(gap>0.) {
            float lo=prior,hi=travel;
            [unroll] for(int j=0;j<3;j++) {
                float t=(lo+hi)*.5;
                h=seed+stepH*t;
                uv=h.xy/h.w*.5+.5;
                gap=h.w-linearDepth(bedDepth.SampleLevel(pointSampler,uv,0));
                if(gap>0.)hi=t;else lo=t;
            }
            h=seed+stepH*hi;uv=h.xy/h.w*.5+.5;
            gap=h.w-linearDepth(bedDepth.SampleLevel(pointSampler,uv,0));
            float reach=saturate(1.-gap/(.157+.08*hi));
            float2 edge=smoothstep(0.,.094,min(uv,1.-uv));
            float weight=edge.x*edge.y*reach*(1.-smoothstep(12.,36.,depth))*smoothstep(.057,.17,hi);
            float3 sampleColor=toDisplay(bedColor.SampleLevel(clampSampler,uv,0).rgb);
            return lerp(fallback,sampleColor,weight);
        }
        prior=travel;
        travel*=1.716;
    }
    return fallback;
}

// A complete, surveyed water surface alongside the tidal plane. The
// headwater UV follows the stream, with unit time along a falling vein.
float3 headwater(Surface i,float3 n,float3 eye,float depth) {
    float3 p=i.pos;
    float3 view=normalize(eye-p);
    float clock=f.eyeTime.w;
    float3 col;
    if(i.kind==66) {
        // Follow a material point through the parabola. Strokes stretch
        // near the foot and flatten into foam as the jets hit the pool.
        float t=i.uv.y;
        float2 jet=float2(p.z*3.71+p.x*.18,t*10.7-clock*3.19);
        float4 detail=grain4(jet*float2(1.78,1.28));
        float warp=.34*(detail.z-.5)+.42*noise(jet*.41);
        float4 splits=grain4(float2(jet.x*2.59+warp,jet.y*1.15));
        float comb=bandNoise(jet*float2(.36,1.66)+.31*detail.zw);
        float sheen=saturate(.69*comb+.14*detail.r+.42*splits.g);
        float froth=smoothstep(.33,.72,sheen+.16*t);
        float rim=smoothstep(.26,.49,abs(i.uv.x-.5));
        float mist=smoothstep(.78,.98,t);
        float3 water=lerp(float3(.137,.242,.262),float3(.56,.715,.73),.29+.62*splits.y);
        col=lerp(water,float3(.897,.933,.929),.51*froth+.17*mist);
        float blade=.5+.5*sin(35.*i.uv.x+5.*warp+p.z*3.);
        col*=.727+.148*detail.b+.24*splits.r-.165*rim+.175*blade;
        col=lerp(col,float3(.69,.767,.769),.41*mist);
    } else {
        // A fast central run and a softer field of eddies through the
        // stones. Downstream distance is continuous between river bends.
        float2 uv=i.h.xy/f.screen.xy;
        float2 riverCoord=float2(p.x,i.uv.x*9.);
        float detail=1.-smoothstep(.021,.082,max(length(ddx(p)),length(ddy(p))));
        float edge=smoothstep(.27,.482,abs(i.uv.x-.5));
        float pool=1.-smoothstep(3.,13.,length((p.xz-float2(-120.,72.))*float2(.93,1.24)));
        float4 cobbles=grain4(p.xz*3.75);
        float4 bed=grain4(p.xz*.82);
        float2 q=riverCoord+float2(-clock*1.92,.24*sin(p.x*.38));
        float4 surge=grain4(q*float2(1.96,3.5)+.46*(bed.gb-.5));
        float2 shift=.204*(cobbles.gb-.5)+.146*(surge.ar-.5);
        float4 swell=grain4((q+shift)*float2(4.61,8.18));
        float4 chop=grain4((q+shift*.52)*float2(12.3,21.6)+.87*swell.rb);
        float4 fine=grain4((q+shift*.14)*float2(54.,78.)+.806*chop.br);
        float4 ripple=grain4(q*float2(22.,36.)+swell.ag+shift*2.);
        float3 rain=impact(p.xz*2.44,clock)+impact(float2(p.x-p.z,p.x+p.z)*3.25+7.65,clock*1.26);
        float3 wake=waterWake(p.xz,f.localPosition.xz,f.localFlow,p.y)*f.localPosition.w+
                    waterWake(p.xz,f.contact.xz,f.flow,p.y)*f.contact.w;
        float2 perturb=(surge.rg-.5)*.135+(swell.ga-.5)*.193;
        perturb+=((chop.ra-.5)*.258+(fine.rb-.5)*.083+(ripple.zw-.5)*.143)*detail;
        perturb+=wake.xy+.126*rain.xy*detail;
        float3 N=normalize(n+float3(perturb.x,0.,perturb.y));
        float3 R=reflect(-view,N);
        float face=saturate(dot(N,view));
        float fres=.042+.91*pow(1.-face,3.7);
        float shade=visibility(p,n);
        // Only the original, undistorted depth can define the contact
        // line. Never sample a projecting branch, hand, or nearby rock
        // in place of the submerged riverbed.
        float d0=bedDepth.Load(int3(i.h.xy,0));
        float gap=max(0.,linearDepth(d0)-rcp(i.h.w));
        float2 distorted=uv+float2(.064,.099)*perturb*saturate(gap*4.68)*saturate(8./max(depth,.01));
        float dz=bedDepth.SampleLevel(pointSampler,distorted,0);
        if(dz<i.h.z||any(distorted<0.)||any(distorted>1.)) { distorted=uv;dz=d0; }
        float thickness=max(0.,linearDepth(dz)-rcp(i.h.w));
        float3 riverbed=toDisplay(bedColor.SampleLevel(clampSampler,distorted,0).rgb);
        float3 tint=exp(-float3(3.21,1.42,1.16)*thickness);
        float3 water=lerp(float3(.037,.172,.185),float3(.052,.338,.318),.28+.37*bed.r+.34*surge.a);
        float veins=1.-smoothstep(.008,.17,abs(.49-swell.w*.46-surge.a*.29-chop.g*.25));
        riverbed+=float3(.054,.109,.076)*veins*veins*detail*shade*smoothstep(.06,.34,thickness);
        float3 base=lerp(water*(.64+.56*shade),riverbed,tint);
        float3 canopy=lerp(float3(.037,.081,.06),float3(.202,.274,.246),bed.y);
        float3 vault=lerp(canopy,toDisplay(radiance(R)),smoothstep(.162,.732,R.y));
        float3 reflected=creekReflection(p,R,depth,vault);
        base=lerp(base,reflected,saturate(fres+.123+.137*swell.r));
        float backlight=pow(saturate(dot(R,f.sun.xyz)),38.);
        base+=float3(.476,.493,.446)*backlight*shade;
        // Fine, broken lines of aerated water fold over the standing
        // waves. Preserve a dark trough on the falling side of each crest.
        float rise=.47*surge.x+.27*swell.g+.26*chop.r;
        float shoal=1.-smoothstep(.016,.214,gap);
        float white=smoothstep(.644,.831,rise+.42*pool+.09*edge+.058*cobbles.w+.051*chop.g);
        float2 drift=(q+shift*.72)*float2(13.,25.)+swell.rg*.671;
        float4 fleck=grain4(drift+1.17*ripple.gr);
        float lace=1.-smoothstep(.017,.14,abs(.432*fleck.r+.298*ripple.w+.27*fine.b-.507));
        float spume=white*lerp(.46,.21+.414*lace+.331*smoothstep(.2,.8,fine.w),detail);
        spume+=shoal*(.064+.41*rise+.16*lace)+.73*wake.z+.31*rain.z;
        float3 foam=lerp(float3(.39,.51,.536),float3(.805,.873,.864),shade);
        col=lerp(base,foam,saturate(spume));
        col+=pow(saturate(.68*chop.g+.65*ripple.w-.286),12.)*.24*detail;
    }
    return fogAt(p,col,depth);
}

[earlydepthstencil]
float4 streamPS(Surface i):SV_Target {
    float3 eye=f.eyeTime.xyz;
    float3 n=normalize(i.normal);
    return float4(toLinear(headwater(i,n,eye,length(eye-i.pos))),1.);
}

// Rock grain is projected from the steepest axis. Creases keep their
// position across the whole ridge, from distant silhouette to arm's reach.
void granite(float3 p,float3 n,float depth,float3 dp,float3 dq,
             inout float3 dye,inout float3 bump,inout float occlusion) {
    float exposure=smoothstep(33.,75.,p.y);
    float cliff=1.-smoothstep(.637,.864,n.y);
    float ledge=1.-smoothstep(.79,.99,n.y);
    float weight=max(cliff,exposure*ledge*.72);
    if(weight<.011)return;
    float3 structure=p+float3(-.237,.076,.148)*p.y;
    float shift=grainAt(structure*.082).g;
    float4 blocks=grainAt(structure*float3(.36,.082,.45)+.914*shift);
    float4 layer=grainAt(structure*float3(.48,.73,.31)+float3(1.1,.63,.89)*blocks.g);
    float seam=.32*shift+.394*blocks.x+.286*layer.r;
    float ridge=.67*blocks.r+.33*layer.b;
    float edge=min(abs(blocks.y-.41),abs(layer.g-.5)+.082);
    float vein=.48+.685*seam+.366*ridge-.324*(1.-smoothstep(.012,.112,edge));
    float3 mineral=lerp(float3(.115,.137,.164),float3(.633,.621,.567),smoothstep(.183,.804,shift*.22+seam*.78));
    float3 coord=p*float3(.299,-.247,.291);
    coord.x+=coord.y*.13;
    float3 w=n*n;w*=w;w/=max(.001,dot(w,1.));
    float4 base=0,g=0;float3 b=0;
    float3 dx=ddx(coord),dy=ddy(coord);
    projectedLayer(coord.zy,dx.zy,dy.zy,dp,dq,11.,w.x,base,g,b);
    projectedLayer(coord.xz,dx.xz,dy.xz,dp,dq,11.,w.y,base,g,b);
    projectedLayer(coord.xy,dx.xy,dy.xy,dp,dq,11.,w.z,base,g,b);
    float3 stone=mineral*vein*(.493+1.03*toDisplay(base.rgb));
    stone+=float3(.083,.072,.048)*smoothstep(.58,.85,layer.z)*smoothstep(.42,.86,blocks.x);
    float moss=smoothstep(.49,.79,n.y*.53+.28*shift+.32*ridge)*(1.-smoothstep(69.,122.,p.y));
    stone=lerp(stone,dye*float3(.91,1.12,.809),moss*.84);
    float frost=smoothstep(116.,147.,p.y+17*(ridge-.47))*smoothstep(.4,.89,n.y+.12*seam);
    stone=lerp(stone,float3(.757,.791,.803),frost);
    dye=lerp(dye,stone,weight);
    occlusion=lerp(occlusion,base.a,weight);
    float3 face=normalize(cross(dp,dq));
    face*=dot(face,n)<0?-1.:1.;
    bump=lerp(bump,b*.76+(face-n)*.363+(layer.rbg-.5)*.281,weight);
}
