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

// The bed holds the large standing waves. Two short pressure waves
// travel down the race and lose height as they approach the bank.
Surface streamVS(InVertex v) {
    float clock=f.eyeTime.w;
    float3 p=v.p;
    float3 n=v.n;
    float3 flow=float3((v.rgb>>16)&255,(v.rgb>>8)&255,v.rgb&255)/255.;
    float open=(v.rgb>>24)/255.;
    float2 a=float2(6.41,2.65),b=float2(9.23,-4.17);
    float u=dot(a,p.xz)-clock*6.18+sin(p.z*3.1);
    float w=dot(b,p.xz)-clock*10.2+.56*cos(p.z+p.x*.51);
    float amount=open*(.004+.011*flow.x+.01*flow.z);
    p.y+=amount*(sin(u)+.61*sin(w));
    n.xz-=amount*(cos(u)*a+.61*cos(w)*b);
    Surface o;
    o.h=mul(f.viewProj,float4(p,1));
    o.pos=p;o.normal=normalize(n);o.rest=v.p;o.restNormal=v.n;
    o.uv=v.uv;o.color=flow;o.openness=open;o.kind=v.kind;
    return o;
}

// Carry a detail field over two overlapping trips. Interpolating the two
// samples at half a cycle keeps the water moving as flow turns around a
// boulder, without stretching the texture farther on every frame.
float4 currentDetail(float2 p,float2 flow,float t,float2 scale) {
    float a=frac(t),b=frac(t+.5);
    float4 first=grain4((p-flow*(a-.5))*scale);
    float4 next=grain4((p-flow*(b-.5))*scale+float2(103.,76.));
    return lerp(first,next,abs(2.*a-1.));
}

// The lower tributary is shallow. The opaque pass supplies the actual
// gravel and submerged silhouettes, with the same depth at camera cuts.
float3 headwater(Surface i,float3 eye,float depth) {
    float3 p=i.pos,view=normalize(eye-p);
    float clock=f.eyeTime.w;
    float2 uv=i.h.xy/f.screen.xy;
    float speed=i.color.x,side=2.*i.color.y-1.,white=i.color.z;
    float2 river=float2(p.x,i.uv.x*8.);
    float2 drift=float2(.7+1.65*speed,side*.97);
    float2 st=river+float2(.06*sin(p.z*2.3),.142*sin(p.x*1.77+.38*p.z));
    float footprint=max(length(ddx(p)),length(ddy(p)));
    float fineRange=1.-smoothstep(.017,.098,footprint);
    float detail=1.-smoothstep(.004,.045,footprint);
    float4 mass=currentDetail(st,drift,.792*clock,float2(1.79,2.73));
    float4 wave=currentDetail(st+.106*(mass.gb-.5),drift*.571,1.387*clock,float2(5.72,10.4));
    float4 cap=currentDetail(st+.047*(wave.ra-.5),drift*.302,2.62*clock,float2(17.33,27.92));
    float4 bead=currentDetail(st+.026*(cap.rg-.5),drift*.146,5.43*clock,float2(51.5,89.));
    float ripple=sin(25.*st.x-9.31*clock+9.32*wave.a+4.47*st.y);
    float2 micro=(mass.ga-.5)*.085+(wave.rg-.5)*.195;
    micro+=fineRange*((cap.ar-.5)*.244+float2(.065,.018)*ripple)+(bead.gr-.5)*detail*.247;
    // Tight crossing trains bend round the same stone as the main flow.
    float2 turn=float2(.775,.38+.427*side);
    float shortWave=sin(dot(st,turn)*52.76-clock*17.16+mass.r*7.98+2.74*cap.a);
    float longWave=sin(13.17*st.x-6.38*st.y-6.816*clock+mass.r*3.6);
    micro+=float2(.058,-.032)*longWave*fineRange+turn*.106*shortWave*detail;
    micro*=.633+.726*speed+.71*white;
    float3 rain=impact(p.xz*2.44,clock)+impact(float2(p.x-p.z,p.x+p.z)*3.25+7.65,clock*1.26);
    float3 wake=waterWake(p.xz,f.localPosition.xz,f.localFlow,p.y)*f.localPosition.w+
                waterWake(p.xz,f.contact.xz,f.flow,p.y)*f.contact.w;
    micro+=wake.xy+.139*rain.xy*detail*f.sun.w;
    float3 N=normalize(i.normal+float3(micro.x,0.,micro.y));
    float3 R=reflect(-view,N);
    float face=saturate(dot(N,view));
    float fres=.021+.93*pow(1.-face,5.);
    float shade=visibility(p,normalize(i.normal));
    float d0=bedDepth.Load(int3(i.h.xy,0));
    float z=rcp(i.h.w),gap=max(0.,linearDepth(d0)-z);
    // Bend a short ray toward the local normal. Fall back to the straight
    // sample when refraction would cross a foreground stone or a hand.
    float path=min(1.54,gap*.819);
    float3 ray=refract(-view,N,.7502);
    float4 refracted=mul(f.viewProj,float4(p+path*ray,1.));
    float2 dst=.5+.5*refracted.xy/max(.001,refracted.w);
    float2 q=lerp(uv,dst,.581*smoothstep(.022,.37,gap));
    float d=bedDepth.SampleLevel(pointSampler,q,0);
    float thickness=linearDepth(d)-z;
    if(d<=i.h.z || any(q<0.) || any(q>1.) || abs(thickness-gap)>.38+.71*gap) {
        q=uv;thickness=gap;
    }
    float3 ground=bedColor.SampleLevel(clampSampler,q,0).rgb;
    float film=saturate(gap*max(.165,abs(dot(view,normalize(i.normal)))));
    float3 absorption=exp(-float3(1.514,.91,.762)*max(0.,min(thickness,1.87*path)));
    float3 body=lerp(float3(.002,.016,.021),float3(.014,.107,.101),.087+.547*mass.r+.174*white);
    float fold=1.-smoothstep(.022,.116,abs(mass.a*.47+.389*wave.r+.141*cap.y-.502));
    ground*=float3(1.263,1.138,.851)*(.913+fold*fold*1.373*shade*fineRange);
    body=lerp(body*(.583+.632*shade),ground,absorption);
    float3 canopy=lerp(float3(.032,.062,.051),float3(.201,.271,.217),mass.y);
    float3 vault=lerp(canopy,toDisplay(radiance(R)),smoothstep(-.112,.612,R.y));
    float3 reflected=creekReflection(p,R,depth,vault);
    float3 base=lerp(body,toLinear(reflected),saturate(fres+.025+.017*speed));
    float chop=dot(i.normal.xz,float2(-.773,.443));
    float trough=smoothstep(.031,.37,chop)*smoothstep(.12,.76,speed);
    base*=1.-.332*trough;
    float sun=saturate(dot(R,f.sun.xyz));
    float spec=(pow(sun,112.)*.635+pow(sun,828.)*1.36)*(.39+.61*shade);
    float flicker=pow(saturate(.78*cap.g+.66*bead.w-.316),12.)*detail;
    spec+=.92*pow(saturate(dot(R,normalize(float3(.58,.41,-.73)))),725.)*fineRange;
    base+=float3(1.,.816,.557)*(spec+flicker*(.37+.6*white));
    // A darker converging trough leads a triangular tongue of foam.
    // The wake seed comes from the actual stone that deflected the flow.
    float ridge=smoothstep(.17,.48,length(i.normal.xz))*.36;
    float boil=.39*mass.r+.273*wave.g+.212*cap.b+.125*bead.y;
    float churn=white*(.56+.32*fineRange)+ridge*speed;
    float lace=1.-smoothstep(.021,.126,abs(.397*wave.a+.299*cap.r+.304*bead.a-.471));
    float fringe=1.-smoothstep(.007,.164,film);
    float front=smoothstep(.59,.99,.623*churn+.72*boil+.172*cap.g+.19*fringe);
    float broken=smoothstep(.126,.86,boil+.252*lace+.246*white);
    float foam=front*(.206+.614*broken+.47*(bead.g-.5)*fineRange);
    float streaks=currentDetail(st+.178*(mass.rg-.5),drift*.712,1.094*clock,float2(3.16,37.4)).a;
    float yarn=smoothstep(.476,.703,.49*streaks+.27*wave.a+.24*boil);
    foam+=fineRange*.463*yarn*saturate(.794*white+.47*ridge+.27*fringe)*(.33+.67*lace);
    float plunge=smoothstep(39.34,39.82,p.y)*(1.-smoothstep(-123.21,-116.29,p.x));
    float driftFoam=.74*white+.35*mass.g+.29*boil+.137*lace;
    foam+=.66*plunge*smoothstep(.413,1.038,driftFoam)*(.38+.62*wave.b);
    foam+=.814*wake.z+.28*rain.z+.267*fringe*lace;
    float3 froth=lerp(float3(.126,.178,.193),float3(.809,.873,.87),.617*shade+.383*boil);
    float3 color=lerp(base,froth,saturate(foam));
    float wetShadow=lerp(.489,.837,boil);
    color*=1.-.46*fringe*saturate(wetShadow+trough);
    color*=.738+.421*mass.a;
    float wet=smoothstep(.001,.046+.039*bead.r,film);
    color=lerp(bedColor.Load(int3(i.h.xy,0)).rgb,color,wet);
    return fogAt(p,toDisplay(max(color,0.)),depth);
}
float4 streamPS(Surface i):SV_Target {
    return float4(toLinear(headwater(i,f.eyeTime.xyz,length(f.eyeTime.xyz-i.pos))),1.);
}

// Wet rock above the river. Bedding and joints crossing one another in
// world space. The face keeps metre-scale ledges at a distance and
// reveals the scanned stone surface and thin fissures on approach.
float3 gorgeStone(float3 p,float3 n,float3 dp,float3 dq,float3 eye,float depth,float wet) {
    float3 view=normalize(eye-p);
    float3 cell=p+float3(.13,.23,-.17)*p.y;
    float4 warp=grainAt(cell*float3(.14,.11,.196));
    float4 block=grainAt(cell*float3(.317,.318,.68)+warp.rgb*.718);
    float4 rift=grainAt(cell*float3(.917,.77,1.87)+block.brg*.641);
    float4 grain=grainAt(cell*float3(1.68,3.27,2.72)+rift.abr*.927);
    float scale=1.-smoothstep(.127,.545,max(length(dp),length(dq)));
    float3 coord=p*float3(.179,-.182,.176);
    coord.xy+=float2(.254*coord.y,-.13*coord.z);
    float3 w=n*n;w*=w;w/=max(.001,dot(w,1.));
    float4 base=0,material=0;
    float3 b=0;
    float3 dx=ddx(coord),dy=ddy(coord);
    projectedLayer(coord.zy,dx.zy,dy.zy,dp,dq,11.,w.x,base,material,b);
    projectedLayer(coord.xz,dx.xz,dy.xz,dp,dq,11.,w.y,base,material,b);
    projectedLayer(coord.xy,dx.xy,dy.xy,dp,dq,11.,w.z,base,material,b);
    // Cross the moss scan with a differently scaled rocky outcrop.
    // The second projection keeps the larger joints when the fine
    // texture filters away partway up the gorge.
    float4 strata=0,hard=0;
    float3 chip=0;
    float2 outcrop=float2(.212*p.x+.184*p.z,-.192*p.y+.032*p.z);
    projectedLayer(outcrop,ddx(outcrop),ddy(outcrop),dp,dq,2.,1.,strata,hard,chip);
    float mineral=dot(toDisplay(base.rgb),float3(.27,.57,.16));
    float bedding=(p.y-.136*p.x+.174*p.z)*.364+warp.y*2.27+block.g*.51+rift.a*.081;
    float layers=abs(frac(bedding)-.5);
    float joint=abs(.64*block.g+.26*rift.y+.10*grain.w-.533);
    float crack=1.-smoothstep(.01,.064,layers);
    float seam=1.-smoothstep(.006,.063,joint);
    float crossing=smoothstep(.31,.71,.73*block.x+.27*warp.r);
    float plateau=smoothstep(.31,.631,rift.x*.58+block.x*.42);
    float grit=.715*mineral+.214*grain.g+.21*rift.a;
    float value=.19+.21*warp.z+.144*block.b+.13*plateau+.111*rift.x;
    float notch=1.-.318*seam*(.59+.41*crossing)-.178*crack*scale;
    float3 rock=toDisplay(strata.rgb);
    float fracture=smoothstep(.17,.647,dot(rock,float3(.251,.591,.158)));
    float3 stone=(float3(.275,.302,.309)+rock*.517)*value*(.32+1.39*grit)*notch;
    stone*=.749+.788*fracture;
    float ledge=smoothstep(.16,.721,n.y+.32*(rift.y-.54)+.17*grain.g);
    float moss=smoothstep(.279,.675,.521*ledge+.172*grain.g+.44*block.r);
    moss*=1.-smoothstep(74.,113.,p.y);
    stone=lerp(stone,float3(.267,.339,.123)*(.163+1.39*grit)*notch*(.61+.86*fracture),moss);
    float3 flat=normalize(cross(dp,dq));flat*=dot(flat,n)>0?1.:-1.;
    float3 N=normalize(lerp(n,flat,.242)+1.131*b+chip*.868+.36*(rift.rbg-.5)+.227*(grain.agr-.5)*scale);
    float sky=.352+.612*saturate(N.y*.75+.55);
    float sun=visibility(p,n)*saturate(dot(N,f.sun.xyz));
    float fill=saturate(dot(N,normalize(float3(.613,.68,-.417))));
    float3 reflected=reflect(-view,N);
    float3 sheen=float3(.588,.716,.751)*pow(saturate(reflected.y*.92+.16),3.)*(.023+.112*wet);
    sheen+=float3(.465,.343,.198)*wet*pow(saturate(dot(reflected,f.sun.xyz)),39.)*sun;
    float4 grainFine=grainAt(p*float3(3.74,7.3,4.21)+grain.rgb);
    float panel=smoothstep(-.064,.158,grainFine.x*.27+.39*grain.r+.34*rift.b-.49);
    float fineCrack=1.-smoothstep(.004,.043,abs(frac(bedding*3.27+.38*grainFine.z+.21*grain.b)-.5));
    stone*=lerp(1.,.598+.786*panel-.253*fineCrack,scale*.576);
    float3 c=toLinear(stone)*(.265+.735*base.a*strata.a)*(sky*float3(.498,.596,.633)+
                  fill*float3(.337,.367,.309)+sun*float3(1.12,1.,.781));
    c+=sheen*notch*notch*(.277+.813*fracture)*(.76-.42*moss)*(.669+.629*panel);
    c*=.436+.676*smoothstep(.15,.68,.4*warp.z+.33*block.b+.27*rift.r);
    return toDisplay(c);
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
