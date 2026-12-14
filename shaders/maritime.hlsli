// Surfaces at the storm line. Distances use metres in the rest pose.
float3 bulkheadGlow(float3 p,float3 n,float3 view,float4 fine) {
    float h=p.y-(p.y>4.?6.36:p.x>17.?2.60:abs(p.z+2.)>11.?2.47:2.25);
    float radial=saturate(1.-abs(n.z));
    float horizon=dot(n,view);
    float hot=exp(-98.*(h+.052)*(h+.052)-radial*2.82);
    float dirt=.79+.21*fine.r;
    float3 center=float3(1.12,.79,.384)*(.42+hot*.93);
    float3 glass=float3(.16,.211,.216)*(.71+.41*fine.g);
    return lerp(glass,center,(.29+.71*hot)*(.48+.52*horizon)*dirt);
}

// Preserve original die colour in sheltered areas. The relative blue
// absorption in the oxidised metal scan separates the oxide from the paint.
void deckMetal(Surface i,float3 n,float3 oxide,float3 relief,float4 flake,
               float patch,float soak,float depth,inout Finish mat) {
    float upward=saturate(n.y);
    float3 p=i.rest;
    float4 grit=grainAt(p*158.7);
    float4 peel=grainAt(p*15.7);
    float bare=smoothstep(.60,.765,peel.r*.48+grit.r*.32+upward*.23+.103*flake.g);
    float salt=smoothstep(.232,.624,oxide.r-oxide.b+.28*(peel.b-.5)+.21*(grit.b-.5));
    float splash=1.-smoothstep(.58,1.22,p.y+.37*(patch-.5));
    float dust=lerp(.19,.025,smoothstep(3.,16.,depth));
    float pores=(grit.g-.5)*dust;
    float close=1.-smoothstep(8.,28.,depth);
    float scale=clamp((oxide.g-.48)*.89+.964+pores,.51,1.34);
    float3 paint=i.color*scale;
    float3 rust=lerp(float3(.162,.088,.055),float3(.547,.258,.102),
                     saturate(.87*peel.g+.51*grit.g-.17));
    float3 steel=float3(.51,.525,.506)*(.63+.45*peel.b+.41*grit.r);
    bool enamel=i.kind==48;
    if(!enamel) {
        rust*=.74;
        salt*=.84;
        bare*=.53;
        paint*=.93;
    }
    // Splashes expose the dark undercoat. The tops of handrails polish
    // to a thinner, bright band that follows the tube all the way round.
    float chips=smoothstep(.59,.73,.43*peel.b+.33*grit.g+.31*flake.g+.09*splash);
    float3 substrate=lerp(paint,rust,salt*.68);
    substrate=lerp(substrate,lerp(rust*.5,steel,grit.b*.57),chips);
    mat.color=lerp(substrate,steel,bare);
    mat.metal=lerp((enamel?.111:.49)*(1.-.76*salt),.88,bare);
    mat.roughness=clamp(.357+.31*salt+.24*(peel.a-.5)-.156*soak-.249*bare,.105,.71);
    float3 patina=grit.brg-.5;
    float etch=close*(.12+.64*chips+.38*salt);
    mat.normal=normalize(n+relief*2.05+(patina-dot(patina,n)*n)*etch);
    mat.occlusion*=1.-.28*chips;
}

// Paint flakes, scores and fresh metal share one boundary. Use a rotated
// metric basis to avoid grids of identical pits on long, straight sections.
// A pixel larger than the relief sees its average rather than crawling grain.
void marineCoating(Surface i,float3 n,float2 plane,float patch,float large,
                   float4 fine,float4 flake,float soak,inout Finish mat) {
    float3 p=i.rest;
    float3 dx=ddx(p),dy=ddy(p);
    // Allow grain along a rail to survive a grazing view of the top.
    float pixel=max(.39*max(length(dx),length(dy)),sqrt(length(cross(dx,dy))));
    float detail=1.-smoothstep(.00064,.0031,pixel);
    float fineDetail=1.-smoothstep(.00036,.00131,pixel);
    bool cast=i.kind==54;
    if(!cast && detail<=0.)return;
    float3 q=p-(2./14.)*float3(1.,2.,-3.)*dot(p,float3(1.,2.,-3.));
    float4 sand=lerp(.5,grainAt(q*101.+.41*fine.bgr),1.-smoothstep(.004,.017,pixel));
    float4 grit=.5,chip=.5;
    float score=0.;
    if(detail>0.) {
        grit=lerp(.5,grainAt(q.yzx*416.+(sand.brg-.5)*1.92),detail);
        chip=lerp(.5,grainAt(p*1151.+grit.rgb),fineDetail);
        // Scratches from sliding one case over another. Skids leave broken,
        // nearly parallel twin lines that cut across older, darker damage.
        float2 axis=plane+float2(.22*plane.y,-.083*plane.x);
        float2 loc=axis*float2(6.8,24.);
        float4 seed=grain4(floor(loc)+53.);
        float2 v=frac(loc)-.5;
        float along=v.x*2.;
        float t=v.y-(seed.y-.5)*.67+(seed.z-.5)*along*.183+.013*(grit.a-.5);
        float width=.006+.02*seed.w;
        float aa=clamp(pixel*10.,.003,.05);
        float slash=min(abs(t),abs(t+.057+.022*along)+.008);
        float edge=1.-smoothstep(width-aa,width+aa,slash);
        score=detail*edge*(1.-smoothstep(.35,.94,abs(along)))*smoothstep(.33,.81,seed.r)
              *saturate(.14+.76*sand.z+.66*(chip.a-.5));
    }
    if(cast) {
        // The casting's two channels measure distance to an impact corner
        // and to a rolled rim. A plain panel carries (1,.5), well inside.
        float2 rim=float2(i.uv.x,min(i.uv.y,1.-i.uv.y)*2.);
        float edge=min(rim.x,rim.y)*.12;
        float seam=1.-smoothstep(.0025,.033,edge+.005*(sand.g-.5));
        float corner=1.-smoothstep(.00,.62,rim.x+.27*(fine.r-.5));
        float side=1.-smoothstep(.29,.91,abs(n.y));
        float4 scale=grainAt(q*26.7+.53*sand.xyz);
        // Long streaks originate underneath a lip. Give the tail a narrow
        // path through the paint while keeping it anchored to the part.
        float along=p.x+.81*p.z;
        float2 run=float2(along*74.+.21*(fine.y-.5),p.y*2.39+.13*scale.g);
        float stream=smoothstep(.54,.85,grain4(run).g*.67+grain4(run*float2(2.1,1.67)).z*.33);
        float tide=item.animation.y==0?1.-smoothstep(.51,.993,p.y+.132*(patch-.5)+.061*(fine.r-.5)):.23;
        float drip=side*stream*smoothstep(.37,1.,i.uv.y);
        float recess=saturate(1.13*(1.-i.openness));
        float broad=.32*flake.r+.35*scale.r+.19*patch+.14*large;
        float bed=smoothstep(.535,.78,broad+.161*recess+.052*tide+.09*corner+.155*drip);
        // Rust grows in connected islands below a seam or a chipped
        // corner. Keep sheltered broad panels intact between those runs.
        float age=.347*scale.y+.271*sand.r+.197*fine.z+.121*flake.w
                     +.219*bed+.163*seam+.074*corner+.087*drip+.069*recess;
        age+=.205*(grit.g-.5)+.163*(chip.b-.5);
        float open=smoothstep(.692,.799,age);
        float split=smoothstep(.729,.763,age);
        float burr=4.*open*(1.-open);
        float bright=smoothstep(.757,.917,age)*saturate(.12+seam*.93+.12*corner-.65*recess);
        float3 enamel=i.color*(.974+.25*(scale.b-.5)+.19*(large-.5)+.146*(fine.g-.5));
        enamel*=1.-.27*tide-.11*drip;
        float3 oxide=lerp(float3(.121,.075,.061),float3(.595,.272,.083),
                          saturate(.34*scale.b+.49*sand.b+.27*grit.r-.27*recess));
        float3 steel=lerp(float3(.254,.276,.26),float3(.74,.71,.608),grit.b);
        float3 hull=lerp(enamel,oxide,.243*bed+.386*drip);
        hull*=1.-.214*burr;
        hull=lerp(hull,oxide,split);
        mat.color=lerp(hull,steel,bright);
        mat.occlusion*=1.-.2*burr-.14*recess;
        float3 bump=(sand.gbr-.5)*(.043+.173*split+.251*burr)+.052*(fine.rgb-.5);
        mat.normal=normalize(n+bump-n*dot(bump,n));
        mat.metal=.069+.798*bright;
        mat.roughness=clamp(.30+.197*patch-.144*tide-.169*bright+.21*split+.113*burr-.083*drip,.099,.75);
    } else {
        // Break up the edges of the measured oxide on the collars
        // and repaired paint strips instead of magnifying the original grain.
        float flaking=detail*smoothstep(.516,.706,.31*grit.g+.29*sand.g+.18*chip.r+
                        .202*saturate(2.*length(i.color-mat.color))+.14*flake.b);
        float exposed=smoothstep(.39,.824,flaking);
        float3 newSteel=float3(.616,.552,.414)*(.58+.57*chip.g);
        float3 layer=lerp(float3(.273,.163,.094),newSteel,exposed);
        mat.color=lerp(mat.color,layer,flaking);
        mat.metal=lerp(mat.metal,.6,flaking);
        mat.occlusion*=1.-.36*(flaking-flaking*flaking);
    }
    float3 burr=(grit.rgb-.5)+.92*(chip.gbr-.5);
    mat.normal=normalize(mat.normal+(.09+.131*sand.a)*(burr-n*dot(burr,n)));
    mat.color*=1.+.377*(grit.b-.5)+.367*(chip.r-.5);
    mat.color=lerp(mat.color,float3(.72,.695,.618),score);
    mat.metal=lerp(mat.metal,.8,score);
    mat.roughness=clamp(mat.roughness+.161*burr.y-.073*soak-.21*score,.112,.754);
}

// Curved pieces carry their own chart. Follow the thread or the midrib
// without a projection seam as the surface rolls over.
float3 acrossChart(Surface i,float3 n) {
    float3 side=ddx(i.pos)*ddy(i.uv.y)-ddy(i.pos)*ddx(i.uv.y);
    float winding=ddx(i.uv.x)*ddy(i.uv.y)-ddy(i.uv.x)*ddx(i.uv.y);
    return unitOr((side-dot(side,n)*n)*(winding<0.?-1.:1.),float3(0,0,0));
}

void shoreFinish(Surface i,float3 n,float wet,inout Finish mat) {
    float3 p=i.rest;
    float pixel=max(length(ddx(p)),length(ddy(p)));
    float close=1.-smoothstep(.0014,.0069,pixel);
    float4 salt=grainAt(p*47.12);
    float4 grain=lerp(.5,grainAt(p*284.37+salt.rag*.714),close);
    if(i.kind==51) {
        float2 uv=i.uv;
        float edge=abs(uv.x*2.-1.);
        float3 side=acrossChart(i,n);
        float4 fiber=grain4(float2(uv.x*44.,uv.y*12.)+.23*salt.rb);
        float crossGrain=sin((uv.y+.065*edge)*159.+.46*salt.g)*close;
        float center=1.-smoothstep(.02,.112,edge);
        float lip=smoothstep(.81,.986,edge)*step(.001,uv.y);
        float strand=1.-smoothstep(.008,.022,max(fwidth(uv.x),fwidth(uv.y)));
        float highlights=.74+.37*salt.r+.174*grain.g+strand*(.37*(fiber.g-.5)+.045*crossGrain);
        float growth=smoothstep(.31,.763,salt.g*.71+grain.b*.29);
        mat.color=i.color*highlights*lerp(float3(.85,.94,.526),float3(1.16,.92,.63),growth);
        mat.color=lerp(mat.color*float3(.839,.791,.537),float3(.462,.318,.078),.29*center+.21*lip);
        mat.normal=normalize(n+.108*(grain.rgb-.5)+.179*(salt.brg-.5)+
                             side*(.314*(fiber.r-.5)*strand+.081*crossGrain*lip));
        mat.occlusion=.67+.31*smoothstep(.004,.068,p.y);
        mat.roughness=.099+.096*salt.b;
    } else if(i.kind==52) {
        // Twine has a second, finer twist in the opposite direction. Filter
        // closely spaced filaments as the projected pitch approaches a pixel.
        float t=i.uv.x+i.uv.y*62.;
        float3 side=acrossChart(i,n);
        float wrap=6.2831853*t;
        float strands=1.-smoothstep(.027,.093,fwidth(t));
        float fibers=1.-smoothstep(.008,.032,fwidth(t));
        float4 flax=grain4(float2(t*77.,i.uv.y*397.)+.13*grain.rg);
        float ridges=sin(wrap*8.+.45*flax.g)*strands;
        float threads=sin(wrap*21.+.74*salt.r)*fibers;
        float lay=lerp(.5,flax.g,strands);
        float tide=1.-smoothstep(.01,.129,p.y+.061*(salt.g-.5));
        mat.color=i.color*(.54+.39*lay+.31*grain.g+.237*salt.b+.109*ridges+.077*threads);
        mat.color*=lerp(float3(1,1,1),float3(.67,.722,.636),tide);
        mat.normal=normalize(n+side*(.214*ridges+.166*threads+.352*(lay-.5))+.42*(grain.rgb-.5));
        mat.roughness=.322+.22*grain.g-.086*wet;
        mat.occlusion=.72+.26*smoothstep(.006,.037,p.y);
    } else {
        // Chipped ochre over slate primer. Wear concentrates on the raised
        // mould seams. The damp skirt is stained by wrack and tube worms.
        float4 stain=grainAt(p*15.1+salt.gbr*.094);
        float4 oxide=grainAt(p*97.+.73*stain.gba);
        float edge=1.-step(.01,i.uv.y);
        float band=1.-smoothstep(.116,.243,p.y+.167*(stain.b-.5)+.083*(salt.r-.5)+.061*(grain.g-.5));
        float tide=1.-smoothstep(.218,.37,p.y+.126*(stain.r-.5)+.042*(salt.r-.5));
        float wear=.394*salt.r+.31*oxide.g+.281*grain.b+.158*stain.g+.086*edge+.073*band;
        float chip=smoothstep(.714,.783,wear+.045*tide);
        float polish=smoothstep(.815,.917,wear);
        float stainLine=1.-smoothstep(.004,.024,abs(i.uv.y-.493)+.008*salt.r);
        float grime=smoothstep(.477,.724,.358*stain.g+.49*salt.b+.262*grain.a);
        float3 paint=i.color*float3(1.,.919,.832)*(.841+.253*stain.r+.21*grain.r-.22*stainLine);
        paint*=1.-grime*(.186+.21*tide)-.059*tide;
        float3 primer=lerp(float3(.161,.104,.072),float3(.41,.411,.391),polish);
        float3 crust=lerp(float3(.116,.119,.057),float3(.428,.41,.198),salt.g);
        mat.color=lerp(paint,primer,chip);
        mat.color=lerp(mat.color,crust,saturate(band*(.951+.78*(oxide.r-.5))));
        mat.normal=normalize(n+(.14+.43*chip+.36*band)*(grain.rgb-.5)+.178*(salt.gba-.5));
        mat.metal=.052+.62*polish;
        mat.roughness=.24+.117*salt.g+.138*chip+.13*band-.126*wet;
        mat.occlusion=.63+.37*smoothstep(.011,.138,p.y);
    }
}

void saltConcrete(Surface i,float3 n,float2 plane,float4 fine,float4 flake,
                  float patch,float large,float depth,float soak,inout Finish mat) {
    float3 p=i.pos;
    float vertical=1.-abs(n.y);
    float up=saturate(n.y);
    float nearField=1.-smoothstep(19.,52.,depth);
    float2 uv=float2(plane.x,-plane.y);
    float4 grain=grain4(uv*132.);
    float4 stream=grain4(uv*float2(47.,1.06)+.18*flake.xy);
    // The chipped course changes height as the formwork is stripped.
    float2 seam=abs(frac((plane+.0014*grain.xy)/float2(3.6,vertical>.55?.556:2.35)+.5)-.5);
    float2 metric=seam*float2(3.6,vertical>.55?.556:2.35);
    float joint=1.-smoothstep(.0009,.0041+.004*grain.r,min(metric.x,metric.y));
    float abrasion=1.-smoothstep(.002,.019,min(metric.x,metric.y));
    float4 rock=0,crack=0;
    float3 bump=0;
    float2 q=uv*.563+float2(.21,-.62)+.053*float2(n.x,n.z);
    projectedLayer(q,ddx(uv)*.563,ddy(uv)*.563,ddx(p),ddy(p),11.,1.,rock,crack,bump);
    float3 dye=toDisplay(rock.rgb);
    float fissure=saturate((.36-dye.g)*3.66);
    float dropout=smoothstep(.38,.625,.41*fissure+.31*flake.r+.41*grain.g+.21*abrasion);
    float runoff=smoothstep(.44,.713,large*.53+stream.r*.32+fine.r*.15);
    float mossTop=1.-smoothstep(.48,1.23,p.y+.49*(patch-.5)+.38*(stream.b-.5));
    float sunken=1.-smoothstep(.64,1.41,p.y);
    float algae=smoothstep(.45,.676,.38*patch+.54*stream.g+.21*grain.g)*mossTop;
    float tide=1.-smoothstep(.042,.124,abs(p.y-.78+.073*(large-.5)+.031*(grain.r-.5)));
    float3 c=mat.color;
    float exposure=saturate(.37+.46*vertical+.75*mossTop+.25*abrasion);
    c*=clamp(1.017+exposure*((dye.g-.403)*1.14+.203*(grain.r-.5)),.53,1.37);
    c=lerp(c,c*float3(.64,.683,.665),dropout*.48*nearField*exposure);
    c*=1.-.42*joint*nearField;
    c*=1.-.4*runoff*vertical;
    float3 patina=lerp(float3(.072,.078,.059),float3(.292,.31,.1),saturate(patch+.68*grain.g-.25));
    if(p.y<.91 && vertical>.54) {
        float4 pores=grainAt(p*211.);
        float4 kelp=grain4(uv*float2(69.,23.)+.27*stream.ab);
        float pool=smoothstep(.39,.694,.532*stream.r+.263*kelp.g+.321*pores.b+.077*mossTop);
        float growth=pool*(1.-smoothstep(.694,.826,p.y+.08*(kelp.r-.5)));
        algae=max(algae,.943*growth);
        patina=lerp(patina,float3(.247,.289,.083)*(.467+.85*kelp.r+.609*pores.a),growth);
        mat.normal=normalize(mat.normal+.274*growth*(pores.rgb-.5));
    }
    c=lerp(c,patina,.87*algae*vertical);
    c*=1.-.36*sunken*vertical;
    c=lerp(c,float3(.72,.65,.51),tide*vertical*.31*grain.b);
    // Narrow oxide trails below the lamp retaining screws and the adjacent
    // conduit. Their roots line up with the fittings on either side of the bay.
    if(abs(n.z)>.78 && abs(abs(p.z+2.)-4.04)<.16 && p.y<2.75) {
        float x=p.x-(p.x<2.66?-5.19:10.55);
        float guide=x+.019*(large-.5)+.007*(grain.r-.5);
        float stain=abs(abs(guide)-.148);
        float drip=exp(-stain*90.)+.44*exp(-stain*24.);
        float metal=exp(-abs(guide-.208)*23.);
        float build=smoothstep(.66,2.,p.y)*(1.-smoothstep(2.31,2.477,p.y));
        float amount=saturate((drip+.42*metal)*build*(.27+.616*stream.x+.46*grain.a));
        c=lerp(c,float3(.375,.161,.038)*(.46+.72*grain.g+.38*large),amount);
    }
    if(up>.88&&p.y<.05)c*=.761+.29*patch;
    if(abs(p.y-3.6)<.04&&up>.7)c*=float3(.68,.733,.774)*(.74+.31*patch);
    // Paint belongs to the concrete. A thin chalky film exposes aggregate
    // at chips and joints, and shares the wet surface's normal and reflection.
    if(up>.933 && (abs(p.y)<.0015 || abs(p.y-3.6)<.0015)) {
        bool yard=p.y<.1;
        float side=min(abs(p.x+12.5),abs(p.x-16.1));
        float gap=abs(p.z+2.8)-20.47;
        float position=(p.z+22.45)/2.62;
        float dash=abs(frac(position+.5)-.5)*2.62;
        float apron=max(max(side-.039,dash-.825),gap);
        float strip=min(abs(p.z-1.16),abs(p.z+5.26));
        float4 bay=abs(p.x-float4(-9.45,-3.62,7.63,12.76));
        float deck=max(strip-.0375,min(min(bay.x,bay.y),min(bay.z,bay.w))-1.115);
        float aa=clamp(.55*depth/max(200.,f.lens.z),.001,.043);
        float border=(yard?apron:deck)+.006*(fine.x-.5)+.008*(grain.r-.5);
        float mark=1.-smoothstep(-aa,aa,border);
        float age=.34*flake.y+.261*grain.y+.239*fine.r+.166*patch+
                  .161*dropout+.321*abrasion+.083*saturate(1.+31.*border);
        float left=1.-smoothstep(.59,.738,age);
        float3 pigment=yard?float3(.737,.664,.392):float3(.858,.527,.211);
        c=lerp(c,pigment*(.691+.219*patch+.221*grain.r+.139*dye.g),mark*left);
    }
    mat.color=c;
    float wet=saturate(soak*.85+runoff*.65+.13*large+.36*sunken);
    mat.normal=normalize(mat.normal+bump*(.488+dropout*.652+.67*abrasion)*nearField+
                         (grain.rgb-.5)*.125*nearField);
    mat.occlusion*=lerp(1.,rock.a,.34*nearField*exposure)*(1.-.22*dropout*nearField*exposure);
    mat.roughness=clamp(lerp(mat.roughness,.141+.226*dropout,wet),.127,.84);
}
