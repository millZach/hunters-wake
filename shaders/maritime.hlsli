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
    bool enamel=i.kind==48||i.kind==53;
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
    mat.color=c;
    float wet=saturate(soak*.85+runoff*.65+.13*large+.36*sunken);
    mat.normal=normalize(mat.normal+bump*(.488+dropout*.652+.67*abrasion)*nearField+
                         (grain.rgb-.5)*.125*nearField);
    mat.occlusion*=lerp(1.,rock.a,.34*nearField*exposure)*(1.-.22*dropout*nearField*exposure);
    mat.roughness=clamp(lerp(mat.roughness,.141+.226*dropout,wet),.127,.84);
}
