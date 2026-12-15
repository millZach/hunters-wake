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
    // Break up the long standing waves where a constriction accelerates
    // the flow. Carry their slopes into reflection and refraction.
    if(v.kind==65) {
        // A constant phase speed keeps neighbouring vertices in sync
        // even late in a match. Local flow offsets never grow with time.
        float2 dir=float2(7.21,-4.12),curl=float2(1.4,.67);
        float bend=dot(curl,p.xz)+2.34*flow.y;
        float t=dot(p.xz,dir)-clock*9.16+1.92*flow.x+1.63*sin(bend);
        float weight=open*(.002+.012*flow.x+.026*flow.z);
        p.y+=weight*sin(t);
        n.xz-=weight*cos(t)*(dir+1.63*cos(bend)*curl);
    }
    p.y+=amount*(sin(u)+.61*sin(w));
    n.xz-=amount*(cos(u)*a+.61*cos(w)*b);
    // An impact locally depresses the surface. The displaced water rolls
    // back out as steep intersecting waves, in the direction of each jet.
    float force=v.uv.y*open;
    if(force>.001) {
        float2 k=float2(5.62,4.13),l=float2(9.054,-2.81),m=float2(2.73,-7.62);
        float a0=dot(p.xz,k)-8.152*clock+.832*cos(2.287*p.z-1.97*clock);
        float a1=dot(p.xz,l)-10.671*clock-.883*sin(1.12*p.x-3.17*clock);
        float a2=dot(p.xz,m)+7.14*clock+.644*cos(1.72*p.z-2.131*clock);
        float peak=sin(a0)+.528*sin(a1)+.672*sin(a2);
        float grade=force*(.093+.043*peak);
        p.y+=force*(.093*peak+.0215*peak*peak-.018);
        n.xz-=grade*(k*cos(a0)+.528*l*cos(a1)+.672*m*cos(a2));
    }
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
    float rush=(i.kind==65?smoothstep(.16,.76,speed+.47*white):0.)*(1.-saturate(i.uv.y));
    float4 slip=0.;
    [branch]if(rush>.002) {
        // Independent eddies slide down the sides of fast water. Distort
        // the capillary waves before the sky and bed are sampled.
        float2 curl=.034*(cap.bg-.5)+.086*(wave.ga-.5);
        slip=currentDetail(st+curl+.045*(mass.yx-.5),drift*.415,2.154*clock,float2(24.3,39.1));
        float2 child=(slip.rg-.5)+.54*(bead.ba-.5);
        float weight=(.098+.226*fineRange+.196*detail)*rush;
        micro+=weight*child;
    }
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
    float gloss=1.-rush*(.17+.215*white+.116*slip.y);
    float3 base=lerp(body,toLinear(reflected),saturate(fres+.025+.017*speed)*gloss);
    base*=lerp(1.,float3(.715,.986,1.011),rush);
    float chop=dot(i.normal.xz,float2(-.773,.443));
    float trough=smoothstep(.031,.37,chop)*smoothstep(.12,.76,speed);
    base*=1.-.332*trough;
    float sun=saturate(dot(R,f.sun.xyz));
    float spec=(pow(sun,112.)*.635+pow(sun,828.)*1.36)*(.39+.61*shade);
    float flicker=pow(saturate(.78*cap.g+.66*bead.w-.316),12.)*detail;
    spec+=.92*pow(saturate(dot(R,normalize(float3(.58,.41,-.73)))),725.)*fineRange;
    base+=float3(1.,.816,.557)*(spec*gloss+flicker*(.37+.6*white));
    // Foam lives in filaments on the leading edge of a wake. A shallow
    // pool under a fall also carries dark, clear return channels between
    // air pockets. Keep the coarse and fine coverage separate so neither
    // clips a whole landing to solid white.
    float ridge=smoothstep(.127,.535,length(i.normal.xz));
    float boil=.39*mass.r+.273*wave.g+.212*cap.b+.125*bead.y;
    float churn=saturate(.88*white+.49*ridge*speed);
    float lace=1.-smoothstep(.019,.166,abs(.397*wave.a+.299*cap.r+.304*bead.a-.471));
    float fringe=1.-smoothstep(.007,.124,film);
    float mask=.497*churn+.567*boil+.106*cap.g+.18*fringe;
    float cracks=smoothstep(.353,.743,.44*wave.g+.32*cap.g+.24*bead.r);
    float foam=smoothstep(.542,.879,mask)*(.278+.538*cracks+.153*lace);
    float streaks=currentDetail(st+.164*(mass.rg-.5),drift*.712,1.094*clock,float2(5.16,36.4)).a;
    float yarn=smoothstep(.504,.724,.49*streaks+.27*wave.a+.24*boil);
    foam+=fineRange*.518*yarn*saturate(.83*white+.283*ridge+.25*fringe)*(.32+.68*lace);
    float jet=i.uv.y;
    // Water piles up against upstream faces in a thin broken V, then
    // wraps around them in strings. Let the slower wakes lose their air.
    if(i.kind==65 && white>.038) {
        float2 rolling=st+.403*(mass.ga-.5)+.092*(wave.bg-.5);
        float2 along=drift+float2(.267*white,side*1.02+.74*(mass.g-.5));
        float4 whorl=currentDetail(rolling,along,1.21*clock,float2(2.154,5.137));
        float4 ropes=currentDetail(rolling+.078*(whorl.gr-.5),along*.49,2.63*clock,float2(8.09,27.4));
        float ridges=.492*whorl.g+.285*ropes.y+.223*cap.x;
        float edge=1.-smoothstep(.012,.094,abs(ridges-.489+.086*(bead.g-.5)));
        float gather=smoothstep(.38,.632,.45*whorl.x+.217*boil+.153*ropes.a+.18*cap.g);
        float air=saturate(.243+gather*.748+edge*.283+.304*(bead.z-.51));
        float pressure=saturate(white*(.80+.34*speed+.321*ridge));
        float cresting=smoothstep(.461,.843,.59*white+.228*wave.a+.147*cap.a+.215*ridge);
        float coverage=lerp(.146,.984,air)*(.239+.761*cresting);
        float holes=smoothstep(.335,.742,.371*cap.a+.38*slip.z+.249*bead.g);
        float pocket=air*(.35+.85*holes);
        float froth=.73*foam*coverage+.39*edge*gather*pressure+.215*cresting*pocket;
        // Air survives in fine trailing chains downstream of the bow.
        float thread=smoothstep(.569,.792,.46*ropes.b+.22*whorl.x+.32*slip.r);
        froth+=thread*pressure*(.45+.37*holes);
        foam=lerp(foam,froth,smoothstep(.038,.491,white)*(1.-.733*jet));
    }
    float crest=0.,flurry=0.;
    [branch]if(jet>.002 || i.kind>65) {
        float apron=1.-smoothstep(.001,.08,jet);
        float fall=jet*(.722+.482*mass.r);
        float2 surge=drift+float2(1.47*fall,1.18*fall*(mass.b-.5));
        float2 swim=p.xz+.437*(mass.ga-.5)+.162*(wave.yz-.5);
        float4 fan=currentDetail(swim,surge,1.216*clock,float2(3.11,3.88));
        float4 spin=currentDetail(swim+.121*(fan.yw-.5),surge*.574,1.92*clock,float2(8.9,13.4));
        float4 spume=currentDetail(swim+.037*(spin.zw-.5),surge*.276,3.47*clock,float2(26.6,31.3));
        float4 mist=currentDetail(swim+.017*(spume.zw-.5),surge*.128,6.63*clock,float2(79.2,83.6));
        float aerated=.331*fan.g+.27*spin.g+.157*spume.r+.124*mist.z+.118*bead.g;
        float edge=1.-smoothstep(.006,.097,abs(aerated+.084*wave.x-.568));
        float flux=.68*fall+.372*ridge+.236*(fan.r-.5)+.131*white;
        float pressure=smoothstep(.03,.69,flux)*(1.-apron);
        float pockets=smoothstep(.235,.83,aerated+.328*(spin.b-.5)+.242*(spume.z-.5)+.139*edge);
        float churned=.14+.658*pockets+.243*edge+.153*(mist.a-.5)*fineRange;
        foam=lerp(foam,saturate(churned),pressure);
        // Slower return flow trails around the shoulders of the roller.
        float scud=smoothstep(.367,.659,.43*spin.x+.38*fan.g+.19*spume.b);
        foam+=.492*(1.-pressure)*scud*smoothstep(.0,.312,jet)*(.41+.59*edge);
        crest=pressure*(.43+.57*ridge);
        flurry=smoothstep(.503,.812,.27*spume.a+.34*mist.r+.39*bead.b)*crest;
        float3 roll=lerp(float3(.026,.083,.088),float3(.335,.447,.433),pockets*.647+edge*.203);
        base=lerp(base,roll,.364*pressure);
        if(i.kind>65) {
            // A shelf has a short transverse surge followed by a darker
            // run-up to the next lip. Foam breaking over it rides the jet.
            float curl=smoothstep(.61,.91,speed);
            foam+=curl*smoothstep(.37,.92,.583*aerated+.362*streaks+.18*spin.y)*.549;
        }
    }
    foam+=.814*wake.z+.204*rain.z+.184*fringe*lace;
    float broken=smoothstep(.606,.846,.357*slip.z+.283*cap.a+.36*bead.y);
    foam+=rush*broken*saturate(.21*ridge+.53*white+.36*fringe);
    float3 froth=lerp(float3(.145,.214,.216),float3(.842,.92,.918),.48*shade+.331*boil+.189*ridge);
    float3 color=lerp(base,froth,saturate(foam));
    color+=flurry*float3(.373,.423,.421);
    color*=1.-.39*fringe*saturate(.491+.31*boil+trough);
    color*=(.789+.374*mass.a)*(.93+.126*bead.w+.198*crest);
    float wet=smoothstep(.001,.046+.039*bead.r,film);
    float bank=min(i.uv.x,1.-i.uv.x);
    if(i.kind==65)wet*=smoothstep(0.,.029,bank);
    else {
        // Taper the sides of the ledge pools into the irregular rock face.
        float rim=.064+.074*mass.g+.029*wave.a;
        wet*=smoothstep(.008,rim,bank);
    }
    float3 visible=fogAt(p,toDisplay(max(color,0.)),depth);
    return toDisplay(lerp(bedColor.Load(int3(i.h.xy,0)).rgb,toLinear(visible),wet));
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
    float3 coord=p*float3(.117,-.124,.111);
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
    float grit=1.107*mineral+.264*grain.g+.221*rift.a-.181;
    float value=.19+.21*warp.z+.144*block.b+.13*plateau+.111*rift.x;
    float notch=1.-.318*seam*(.59+.41*crossing)-.178*crack*scale;
    float3 rock=toDisplay(strata.rgb);
    float fracture=smoothstep(.17,.647,dot(rock,float3(.251,.591,.158)));
    // Let the scanned fissures carry through the damp face. Lichen and
    // water collect on opposite sides of the same narrow ledges.
    float4 facet=grainAt(p*float3(2.21,3.086,2.63)+.415*grain.rgb);
    float pit=smoothstep(.175,.575,mineral-.119*seam+.137*(facet.w-.5));
    float3 stone=(float3(.22,.264,.281)+rock*.665)*value*(.21+1.392*grit)*notch;
    stone*=.59+.91*fracture;
    stone*=.452+.665*pit+.33*facet.b;
    float ledge=smoothstep(.16,.721,n.y+.32*(rift.y-.54)+.17*grain.g);
    float moss=smoothstep(.279,.675,.521*ledge+.172*grain.g+.44*block.r);
    moss*=(1.-smoothstep(74.,113.,p.y))*smoothstep(.281,.628,.573*rift.g+.323*grain.r+.213*facet.z);
    stone=lerp(stone,float3(.223,.294,.123)*(.227+1.47*grit)*notch*(.58+.93*fracture),moss);
    stone+=float3(.159,.157,.084)*smoothstep(.564,.72,facet.y*.38+.274*grain.b+.346*warp.g)*pit;
    float3 flat=normalize(cross(dp,dq));flat*=dot(flat,n)>0?1.:-1.;
    float3 N=normalize(lerp(n,flat,.156)+1.412*b+chip*1.03+.473*(rift.rbg-.5)+.348*(grain.agr-.5)*scale);
    float sky=.352+.612*saturate(N.y*.75+.55);
    float sun=visibility(p,n)*saturate(dot(N,f.sun.xyz));
    float fill=saturate(dot(N,normalize(float3(.613,.68,-.417))));
    float3 reflected=reflect(-view,N);
    float3 sheen=float3(.588,.716,.751)*pow(saturate(reflected.y*.92+.16),3.)*(.043+.151*wet);
    sheen+=float3(.465,.343,.198)*wet*pow(saturate(dot(reflected,f.sun.xyz)),39.)*sun;
    float4 grainFine=grainAt(p*float3(3.74,7.3,4.21)+grain.rgb);
    float panel=smoothstep(-.064,.158,grainFine.x*.27+.39*grain.r+.34*rift.b-.49);
    float fineCrack=1.-smoothstep(.004,.043,abs(frac(bedding*3.27+.38*grainFine.z+.21*grain.b)-.5));
    stone*=lerp(1.,.598+.786*panel-.253*fineCrack,scale*.576);
    float3 c=toLinear(stone)*(.265+.735*base.a*strata.a)*(sky*float3(.498,.596,.633)+
                  fill*float3(.337,.367,.309)+sun*float3(1.12,1.,.781));
    c+=sheen*notch*notch*(.192+.966*fracture)*(.81-.56*moss)*(.363+.847*panel)*(.412+.872*pit);
    c*=.436+.676*smoothstep(.15,.68,.4*warp.z+.33*block.b+.27*rift.r);
    // Reflected aerated water lights the wet underside of the final ledge.
    float splash=wet*(1.-smoothstep(1.1,5.3,abs(p.x+126.73)))*(1.-smoothstep(41.,49.,p.y));
    if(splash>.004) {
        float2 film=p.zy*float2(4.182,.83)+float2(.328*block.z,.974*f.eyeTime.w);
        float4 rip=grain4(film+.348*grain.rb);
        float4 band=grain4(film*float2(5.709,4.191)+rip.ra);
        float glint=smoothstep(.29,.86,dot(reflected,normalize(float3(1.,.52,-.18)))+.155*(rip.y-.5));
        float light=.71*rip.r+.29*band.g;
        c+=splash*float3(.154,.223,.236)*(.043+.438*glint)*notch*notch*(.19+.893*light);
    }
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
