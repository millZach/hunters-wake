// Opaque safety glass over the sealed rooms. Trace the wall, cabinet run,
// overhead lighting and conduit in metres in the same station coordinates
// for both window banks, the door, its deadlight and planar reflections.
float inStrip(float dist,float width,float aa) {
    return 1.-smoothstep(width-aa,width+aa,abs(dist));
}
float3 roomBeyond(float3 p,float3 ray,float footprint) {
    bool pump=p.x<0.;
    float3 lo=pump?float3(-10.104,3.75,-4.532):float3(4.904,3.75,-4.37);
    float3 hi=pump?float3(-1.438,6.704,.319):float3(14.122,6.496,-.132);
    float3 mid=(hi+lo)*.5;
    float3 face=lerp(lo,hi,step(0.,ray));
    float3 inv=(2.*step(0.,ray)-1.)/max(.0001,abs(ray));
    float3 t=(face-p)*inv;
    float wallDepth=max(.001,min(min(t.x,t.y),t.z));
    float3 hit=p+wallDepth*ray;
    // The doubled diffuser tubes sit inboard of the cable trays. Their warm
    // or cold bounce is fixed in the room, independent of the window tint.
    float ceiling=step(t.y,min(t.x,t.z))*step(.0,ray.y);
    float floorHit=step(t.y,min(t.x,t.z))*step(ray.y,.0);
    float3 hue=pump?float3(1.,.669,.354):float3(.627,.85,.928);
    float bayX=frac((hit.x-mid.x)/3.+.5)-.5;
    float bayZ=abs(hit.z-mid.z)-1.065;
    float pool=exp2(-4.*bayX*bayX-.88*bayZ*bayZ);
    float aa=clamp(.006+.004*wallDepth+footprint,.006,.072);
    float u=t.x<t.z?hit.z:hit.x;
    float2 panel=float2(u,hit.y);
    float4 wear=grain4(panel*float2(1.83,.67));
    float plaster=.096+.115*wear.g+.089*smoothstep(4.,6.4,hit.y);
    float3 shell=float3(.081,.1,.109)+hue*(plaster*(.31+.69*pool));
    shell*=1.-.4*inStrip(frac(u/.82+.5)-.5,.017,aa);
    shell*=1.-.5*inStrip(hit.y-5.898,.049,aa);
    shell*=1.-.7*floorHit;
    float edge=inStrip(bayX,.29,aa)*inStrip(bayZ,.138,aa);
    float tubes=inStrip(bayX,.261,aa*.45)*inStrip(abs(bayZ)-.053,.029,aa);
    float3 above=hue*(.109+.175*pool+.23*edge+1.42*tubes);
    above*=1.-.4*inStrip(frac(hit.x/1.5)-.5,.012,aa);
    shell=lerp(shell,above,ceiling);

    // A run of equipment back-to-back along the centre. Dark enamel,
    // recessed gauges, ventilated steel doors and small powered indicators.
    float3 extent=float3((hi.x-lo.x)*.5-(pump?.86:.938),1.064,.414);
    float3 centre=float3(mid.x,4.701,mid.z);
    float3 enter=(centre-p)*inv-extent*abs(inv);
    float3 leave=(centre-p)*inv+extent*abs(inv);
    float rackDepth=max(enter.x,max(enter.y,enter.z));
    float3 rack=p+ray*rackDepth;
    float x=rack.x-centre.x+extent.x;
    float unit=floor(x/1.04);
    float4 key=grain4(float2(unit,mid.x));
    float2 d=float2((frac(x/1.04)-.5)*1.04,rack.y-5.241);
    float shelf=step(0.,rackDepth)*step(rackDepth,min(min(leave.x,leave.y),min(leave.z,wallDepth)));
    float endGrain=step(enter.z,max(enter.x,enter.y));
    float mode=fmod(max(unit,0.)+(pump?1.:0.),4.);
    float screenUnit=step(1.,mode)*step(mode,2.);
    float slot=inStrip(d.x,.498,aa);
    float3 rackColor=float3(.056,.068,.071)+hue*(.021+.119*key.b)*slot;
    float inset=inStrip(d.x,.436,aa)*inStrip(d.y,.246,aa);
    float screen=inStrip(d.x+.114,.211,aa)*inStrip(d.y,.132,aa);
    float terminals=inStrip(d.x-.28,.085,aa)*inStrip(d.y,.191,aa);
    float louvers=inStrip(d.x,.32,aa)*inStrip(d.y+.476,.132,aa);
    rackColor*=1.-.65*inset;
    float2 pixel=float2(d.x+.114,d.y);
    float chart=inStrip(pixel.y-.071*sin(pixel.x*27.+unit)*sin(22.*pixel.x-.3),.006,aa);
    float active=step(.286,key.r);
    float bars=inStrip(frac(d.y*38.)-.5,.17,aa*5.)*step(pixel.x,-.081);
    float gauge=inStrip(length(float2(abs(pixel.x)-.135,pixel.y)),.089,aa);
    float needle=inStrip(d.x+.12+floor(-pixel.x*6.+.6)*.164+.59*d.y,.006,aa);
    float dials=(.123+.156*gauge*(1.-.85*needle))*gauge;
    float display=screen*lerp(.043,.089+.144*key.g+.179*chart+.117*bars,active);
    rackColor+=hue*lerp(dials,display,screenUnit);
    rackColor*=1.-.53*louvers*inStrip(frac(rack.y*24.)-.5,.225,aa*4.);
    float2 lightPitch=float2((d.x-.28)*16.,(d.y+.071)*15.);
    float2 lamp=frac(lightPitch+.5)-.5;
    float bulb=inStrip(length(lamp),.186,aa*11.)*terminals;
    float on=step(.61,grain4(floor(lightPitch+.5)+unit).g)*step(1.,mode);
    rackColor+=lerp(float3(.274,.793,.617),float3(.99,.442,.122),step(.12,d.y))*bulb*on;
    rackColor+=hue*(.156*inStrip(d.y-.498,.012,aa)
        +.12*inStrip(d.y-.298,.016,aa)*inStrip(d.x+.214,.132,aa));
    float3 steel=float3(.079,.092,.101)+hue*(.021+.081*key.y+.139*step(enter.x,enter.y));
    steel*=1.-.31*inStrip(frac(rack.z*5.)-.5,.051,aa);
    shell=lerp(shell,lerp(rackColor,steel,endGrain),shelf);

    // Near pipe risers and their saddles interrupt the view to the racks.
    float pipeDepth=(mid.z-sign(ray.z)*1.343-p.z)*inv.z;
    float3 near=p+ray*pipeDepth;
    float span=abs(frac((near.x-mid.x+.27)*.371)-.5)*2.695;
    float r=(pump?.098:.048)+.021*inStrip(frac(near.y*1.214)-.5,.042,aa);
    float inView=step(.0,pipeDepth)*step(pipeDepth,wallDepth);
    float mask=inStrip(span,r,aa)*inView;
    float glint=inStrip(span-.56*r,.19*r,aa);
    shell=lerp(shell,float3(.034,.043,.046)+hue*(.051+.134*glint),mask);
    // Suspended cable bundle bows between the risers, with clips and
    // separate insulation relief. A return pipe continues to the rear.
    float loop=frac((near.x-mid.x+.27)*.371+.5)-.5;
    float bow=1.-4.*loop*loop;
    float wire=near.y-6.162+.258*bow;
    float bundle=max(inStrip(wire,.022,aa),inStrip(wire+.093*bow,.012,aa));
    float bar=inStrip(near.y-6.189,pump?.088:.041,aa);
    float strap=inStrip(span-.148,.027,aa)*inStrip(near.y-6.153,.148,aa);
    float3 iron=float3(.043,.048,.046)+hue*(.089*bar+.132*strap);
    shell=lerp(shell,iron,inView*max(max(bundle,bar),strap));
    return shell;
}

float3 roomGlass(float3 p,float3 n,float3 v,float3 reflected,float3 tint,float streak,float depth) {
    float2 anchor=float2(abs(n.x)>.68?p.z:p.x,p.y);
    float mu=saturate(abs(dot(n,v)));
    float resolution=depth/(max(200.,f.lens.z)*max(.29,mu));
    float close=1.-smoothstep(.0038,.028,resolution);
    float tracks=bandNoise(anchor*float2(47.,1.19)+.078*sin(anchor.y*18.));
    float4 scum=grain4(anchor*float2(157.,7.6));
    float4 beads=grain4(anchor*139.+1.61*scum.rg);
    float drip=smoothstep(.545,.709,.4*tracks+.41*scum.r+.19*beads.r);
    float lens=smoothstep(.674,.868,beads.z)*(1.-.71*drip)*close;
    float3 ripple=normalize(n+(beads.xyw-.5)*(.006+.052*lens)+.017*(scum.yzx-.5)*drip);
    float3 ray=normalize(-v+.367*(ripple-n));
    float3 inside=roomBeyond(p,ray,resolution);
    float warm=step(tint.b,tint.r);
    inside=lerp(inside,inside*float3(1.15,.973,.756)+float3(.044,.032,.011),.72*warm);

    float3 R=normalize(lerp(reflected,reflect(-v,ripple),.89));
    float horizon=.059*bandNoise(R.xz*19.);
    float3 coast=lerp(float3(.042,.074,.066),float3(.116,.172,.166),saturate(.36+R.y*1.761));
    float3 outside=lerp(coast,toDisplay(radiance(R)),smoothstep(.088+horizon,.138+horizon,R.y));
    float salt=(1.-smoothstep(.023,.178,abs(p.y-(abs(n.x)>.68?5.21:4.725))+.086*(scum.y-.5)))
               *(.29+.4*tracks+.29*beads.g);
    float film=.57*streak+.23*tracks+.2*scum.a;
    float blend=.145+.697*pow(1.-mu,3.)+.138*tracks;
    float3 window=lerp(inside,outside,saturate(blend));
    window=lerp(window,float3(.374,.413,.389),.31*salt+.239*smoothstep(.53,.83,film));
    window*=1.+.15*(film-.5)-.11*drip;
    window+=lens*(.254*beads.y-.092)+.074*drip*smoothstep(.698,.899,scum.y);
    return window;
}
