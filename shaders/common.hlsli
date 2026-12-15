struct Frame {
    column_major float4x4 viewProj;
    column_major float4x4 mirrorProj;
    column_major float4x4 sunProj;
    column_major float4x4 closeSun;
    column_major float4x4 invViewProj;
    column_major float4x4 previousViewProj;
    float4 temporal; // history weight, fixed camera, enabled, sample index
    float4 eyeTime;
    float4 screen;  // width, height, water line, reflected plane
    float4 sun;     // point towards the sun, rain intensity
    float4 state;   // hunt blend, role, feedback, remote veil
    float4 contact; // opponent ground position, visible
    float4 coverA;
    float4 coverB;
    float4 flow;
    float4 localFlow;
    float4 localPosition;
    float4 interaction; // tracking progress, local veil, local and remote recall grace
    float4 beacon; // receiver centre, 0 off, 1 open, 2 Kestrel, 3 Mantle, 4 contested
    float4 echoA,echoB; // recall origin and seconds since departure
    float4 kestrel; // gaze direction in head space, close approach, reaction (+contact, -focus)
    float4 mantle; // same head-local expression, indexed by role across seat swaps
    float4 departure; // Motion and time at the last pose before recall.
    float4 lens; // Focus and radius (studies only), projected focal length in pixels.
    float4 grip; // Other, local and echo finger curl, then echo wrist charge.
    float4 control; // Beacon scores, then local and remote wrist charge.
    float4 touch; // confirmed contact point and seconds remaining
    float4 field; // Rook, Sail, camouflage, island
    float4 hearth;
    float4 hunterState; // local shade, impact, wound and optical magnification
    float4 soles[4]; // World position and half width of each boot or foot.
    float4 footAxis; // Lateral directions for remote and local feet.
    float4 wells[2]; // Flooded hatch positions and age of the outgoing ripple.
    column_major float4x4 bones[63]; // other, local, last departure
    float4 paws[10]; // Two nearby animals, four ground contacts and one axis/root each.
};
struct Instance {
    column_major float4x4 model;
    float4 animation; // 0 normal, 1 tide, 2 near shadow, 3 deck / asset, travel speed (2 for recall), stride or dissolve
    float4 coat;     // local bark and moss colour, then blend
    float4 limb;     // angle, shoulder travel in local YZ and stride lift
};
[[vk::binding(0,0)]] ConstantBuffer<Frame> f;
[[vk::push_constant]] ConstantBuffer<Instance> item;
[[vk::binding(1,0)]] Texture2D<float> shadowMap;
[[vk::binding(2,0)]] Texture2D<float4> reflectionMap;
[[vk::binding(3,0)]] Texture2D<float4> grain;
[[vk::binding(4,0)]] Texture2D<float> letters;
[[vk::binding(5,0)]] SamplerState wrapSampler;
[[vk::binding(6,0)]] SamplerState clampSampler;
[[vk::binding(7,0)]] SamplerState pointSampler;
[[vk::binding(10,0)]] Texture2DArray<float4> albedoMap;
[[vk::binding(11,0)]] Texture2DArray<float4> reliefMap;
[[vk::binding(12,0)]] Texture2D<float4> horizonMap;
[[vk::binding(13,0)]] Texture2D<float4> bedColor;
[[vk::binding(14,0)]] Texture2D<float> bedDepth;
[[vk::binding(17,0)]] Texture2D<float4> shoreline;
[[vk::binding(18,0)]] Texture2D<float4> lampData;
[[vk::binding(19,0)]] Texture2D<float4> skyField;

// Clamp each reflection inside its own texels so ripples never pull
// pixels from the other floor, including on odd-size displays.
float3 mirrored(float2 uv,bool deck) {
    float2 quarter=ceil(f.screen.xy*.25);
    float2 tile=deck?quarter:quarter*2.;
    float2 offset=deck?float2(0,2.*quarter.y):0;
    float2 at=offset+clamp(uv*tile,.5,tile-.5);
    return reflectionMap.SampleLevel(clampSampler,at/(quarter*float2(2.,3.)),0).rgb;
}

float3 radiance(float3 v) {
    // Only the cloud vault is used. The entire landscape is real scene geometry.
    float h=max(.082,v.y);
    float2 uv=float2(atan2(v.z,v.x)*.15915494+.27+f.eyeTime.w*.00042,
                     .5-asin(min(.9999,h))*.31830989);
    float3 sky=horizonMap.SampleLevel(wrapSampler,uv,0).rgb;
    float3 light=pow(max(.001,sky*.86),1.18)*float3(.43,.52,.61);
    return lerp(float3(.383,.462,.516),light,smoothstep(.06,.36,v.y));
}
float3 toLinear(float3 c) {return max(0,c)*max(0,c);}
float3 toDisplay(float3 c) {return sqrt(max(c,0));}
static const float3 cold = float3(.41,.52,.57);
static const float3 cloud = float3(.78,.83,.85);
static const float3 light = float3(1.0,.92,.79);
float noise(float2 p) {
    return grain.SampleLevel(wrapSampler,(p+.5)/256.0,0).r;
}
float4 grain4(float2 p) {return grain.SampleLevel(wrapSampler,(p+.5)/256.0,0);}
float bandNoise(float2 p) {
    float2x2 m=float2x2(1.72,1.065,-1.065,1.72);
    float n=noise(p)*.54;
    p=mul(m,p);n+=noise(p)*.26;
    p=mul(m,p);n+=noise(p)*.135;
    return n+.065*noise(mul(m,p));
}
float linearDepth(float d) {
    float farZ=f.field.w>.5?(f.eyeTime.y>92.?2050.:1090.):392.;
    return f.lens.w/(1.-d*(1.-f.lens.w/farZ));
}
float3 fogAt(float3 p,float3 color,float depth) {
    float density=.0041+.00555*exp(-max(p.y,0)*.18);
    if(f.field.w>.5)density=lerp(.0069+.0027*exp(-max(p.y,0)*.06),.000785,smoothstep(65.,151.,f.eyeTime.y));
    if(f.field.w>.5) {
        density*=lerp(.823+.262*f.sun.w,1.,smoothstep(52.,82.,f.eyeTime.y));
        density*=1.-.503*smoothstep(17.,103.,p.y);
        density*=1.-.191*smoothstep(23.,114.,depth)*(1.-smoothstep(141.,370.,depth));
    }
    float mist=1-exp(-density*max(depth-8,0));
    float bank=saturate(.5+(.6-bandNoise(float2(p.x+p.z*.77,p.y*2.3)*.064+f.eyeTime.w*.018))*2.7);
    if(f.field.w>.5) {
        // Break the horizontal component with both plan axes. A single
        // slanted slice leaves long stripes across a flat sea.
        float2 drift=float2(p.x+.43*p.z,p.z-.43*p.x)+float2(.29,.71)*p.y;
        bank=saturate(.5+(.57-bandNoise(drift*.022+f.eyeTime.w*.008))*1.69);
    }
    float ribbon=exp(-abs(p.y-12)*.16)*smoothstep(29,112,depth)*bank;
    float high=smoothstep(97,194,depth)*(1-smoothstep(0,17,abs(p.y-46-8*bank)));
    float spray=smoothstep(18,38,depth)*exp(-abs(p.y-1.18-.94*bank)*.56)*smoothstep(.21,.9,bank);
    if(f.field.w>.5) {
        float aerial=smoothstep(60.,154.,f.eyeTime.y);
        ribbon*=1.-.45*aerial;
        high*=1.-.54*aerial;
        spray*=1.-.81*aerial;
        float2 toFalls=(p.xz-float2(-121.,72.))*float2(.77,1.);
        float sprayPool=exp(-dot(toFalls,toFalls)*.0067-abs(p.y-43.)*.139);
        ribbon+=2.33*sprayPool*(.47+.74*bank)*smoothstep(2.,18.,depth);
        high+=1.21*smoothstep(66.,130.,depth)*(1.-smoothstep(2.,21.,abs(p.y-63.-19.*bank)));
        ribbon+=.74*smoothstep(57.,178.,depth)*exp(-abs(p.y-17.-24.*bank)*.161)*smoothstep(.38,.61,bank);
    }
    float coast=smoothstep(23,65,-p.x)*(1.-smoothstep(8,34,abs(p.z-6.6)));
    mist*=1.-.46*coast*(1.-smoothstep(34.,71.,-p.x));
    if(f.field.w>.5) {
        mist*=1.-.39*smoothstep(24.,72.,f.eyeTime.y);
        mist=lerp(mist,1.,smoothstep(693.,983.,depth)*(1.-smoothstep(91.,170.,f.eyeTime.y)));
        bank=lerp(bank,.52,smoothstep(151.,460.,depth)*.54);
    }
    float3 fog=lerp(float3(.36,.458,.51),float3(.668,.72,.752),.5+.47*bank);
    if(f.field.w>.5) {
        float ray=pow(saturate(dot(normalize(p-f.eyeTime.xyz),f.sun.xyz)),4.5);
        float sunbreak=ray*(1.-.8*smoothstep(.62,1.49,f.sun.w));
        fog=lerp(fog,float3(.84,.791,.65),.78*sunbreak);
        fog*=lerp(float3(.91,.982,.952),float3(1.19,1.12,.98),sunbreak);
    }
    return lerp(color,fog,saturate(mist+.28*ribbon+.19*high*bank+.187*spray));
}
// The left tile covers the station. The right tile follows the camera
// in whole light-space texels. Gather four depth comparisons per tap so
// bias, penumbra and the cascade seam are independent of camera jitter.
float shadowTap(float2 pixel,float refZ,float tile) {
    const float2 uv=(pixel+float2(tile,.0))/float2(4096.,2048.);
    float4 z=shadowMap.GatherRed(pointSampler,uv);
    float4 lit=step(refZ,z);
    float2 w=frac(pixel-.5);
    return lerp(lerp(lit.w,lit.z,w.x),lerp(lit.x,lit.y,w.x),w.y);
}
float filteredShadow(float3 pos,float slope,float texel,float tile) {
    float2 pixel=(.5+.5*pos.xy)*2048.;
    // The orthographic depth span is 146 m in both projections.
    float refZ=pos.z-texel*(.31+1.41*slope)/146.;
    const float2 spread=float2(.44,1.07);
    return .25*(shadowTap(pixel+spread,refZ,tile)+shadowTap(pixel-spread,refZ,tile)
                 +shadowTap(pixel+float2(spread.y,-spread.x),refZ,tile)
                 +shadowTap(pixel+float2(-spread.y,spread.x),refZ,tile));
}
float visibility(float3 p,float3 n) {
    float slope=1.-saturate(dot(n,f.sun.xyz));
    float3 nearQ=mul(f.closeSun,float4(p+n*.0043,1)).xyz;
    float edge=max(abs(nearQ.x),abs(nearQ.y));
    float blend=smoothstep(.76,.987,edge);
    float localLight=1.;
    if(blend<1. && nearQ.z>0 && nearQ.z<1)
        localLight=filteredShadow(nearQ,slope,14./2048.,2048.);
    if(blend==0.)return localLight;
    float3 q=mul(f.sunProj,float4(p+n*.0175,1)).xyz;
    if(any(abs(q.xy)>.996) || q.z<0 || q.z>1) return lerp(localLight,1.,blend);
    float farLight=filteredShadow(q,slope,64./2048.,0.);
    return lerp(localLight,farLight,blend);
}
float indoor(float3 p) {
    float3 a=abs(p-float3(2.,1.,-2.));
    float inside=(1-smoothstep(11.9,13.3,a.x))*(1-smoothstep(2.95,4.53,a.z))*(1-smoothstep(3.0,3.4,p.y));
    float roof=(1-smoothstep(7,8.5,abs(p.x-.5)))*smoothstep(13.75,17.3,abs(p.z+2));
    return max(inside,roof*(1-smoothstep(4.1,4.7,p.y)));
}
// Indexed by LampField on load. Each pair is a world-space centre and
// influence radius followed by the luminous half extents and material.
float4 lampEntry(uint index) {
    return lampData.Load(int3(index&511,index>>9,0));
}
float3 campLight(float3 p,float3 n,float3 base) {
    if(f.hearth.w<.5)return 0;
    float3 to=f.hearth.xyz-p;
    float d=dot(to,to);
    float face=saturate(dot(n,to*rsqrt(max(.001,d))));
    float3 glow=f.hearth.w>1.5?float3(2.66,1.104,.274)*(.986+.055*sin(2.53*f.eyeTime.w)):float3(2.44,1.061,.255);
    return (base+.024)*glow*(.162+.84*face)*saturate(1.-d/24.)/(.267+d);
}
float3 lamps(float3 p,float3 n,float3 view,float3 reflectance,float rough) {
    int3 cell=int3(floor(p+float3(64,4,32)));
    if(any(cell<0)||any(cell>=int3(96,32,64)))return campLight(p,n,reflectance);
    uint2 run=uint2(lampEntry((cell.y*64+cell.z)*96+cell.x).xy);
    float3 result=0;
    [loop]for(uint k=0;k<run.y;k++) {
        uint at=run.x+2*k;
        float4 light=lampEntry(at),shape=lampEntry(at+1);
        float3 delta=light.xyz-p;
        // A strip illuminates over its length. Round lamps stay soft at
        // close range and the falloff reaches zero with a flat derivative.
        float3 edge=delta-clamp(delta,-shape.xyz,shape.xyz)*.65;
        float d2=dot(edge,edge);
        if(d2>=light.w*light.w)continue;
        float reach=saturate(1.-d2/(light.w*light.w));
        float3 dir=edge*rsqrt(max(.0001,d2));
        float incidence=saturate(.154+.846*dot(n,dir));
        float3 halfRay=view+dir;
        float glint=saturate(dot(n,halfRay)*rsqrt(max(.0001,dot(halfRay,halfRay))));
        float radiance=reach*reach;
        float3 tint;
        if(shape.w==38. || shape.w==62.) {
            if(shape.w==62.) {
                float behind=delta.x*(light.x<7.52?1.:-1.);
                radiance*=(1.-smoothstep(.013,.237,behind))*(1.-smoothstep(2.75,3.10,p.y));
            }
            float size=max(.091,shape.y);
            float power=clamp(size*3.62,.39,3.08);
            radiance*=power/(.224+1.39*size*size+d2);
            tint=float3(1.0,.392,.103);
        } else if(shape.w==47.) {
            radiance*=.36/(.192+d2);
            tint=float3(1.,.583,.221);
        } else {
            float length=max(shape.x,shape.z);
            float hood=1.-smoothstep(-.023,.26,-delta.y);
            if(shape.w==8.) {
                radiance*=1.21*hood/(.567+d2);
                tint=lerp(float3(.077,.581,.53),float3(.089,.839,.746),f.state.x);
            } else {
                radiance*=(.104+.349*length)*lerp(1.,hood,smoothstep(.19,.51,length))/(.371+d2);
                tint=float3(1.,.837,.59);
            }
        }
        float highlight=pow(glint,lerp(123.,17.,rough))*(1.-rough)*.273;
        result+=tint*radiance*(reflectance*(.081+.919*incidence)+highlight*incidence);
    }
    return result;
}
// Jitter the centre, size, lifetime and strength on every strike. Keep
// both rings inside the footprint so a ripple never ends on a tile edge.
float3 impact(float2 where,float time) {
    float2 cell=floor(where);
    float4 seed=grain4(cell);
    float cycle=time*(1.21+.84*seed.w)+seed.z;
    float4 storm=grain4(cell+floor(cycle)*float2(59,17));
    float2 d=frac(where)-lerp(.307,.693,storm.xy);
    float age=frac(cycle);
    float r=length(d);
    float phase=r-(.16+.151*storm.w)*sqrt(age);
    float amp=smoothstep(.22,.91,storm.z)*(1.-smoothstep(.04,.74,age));
    float pulse=sin(phase*185.)*exp(-47.*abs(phase));
    float bead=exp(-41.*r-21.*age);
    return float3(d*(pulse/max(.05,r)),bead+.078*abs(pulse))*amp;
}
float3 waterWake(float2 q,float2 origin,float4 flow,float surface) {
    float2 d=q-origin;
    float speed=length(flow.xy);
    float2 forward=flow.xy/max(.02,speed);
    float v=-dot(d,forward);
    float side=abs(dot(d,float2(-forward.y,forward.x)));
    float dist=length(d);
    float tail=exp(-.9*abs(v)-9.*abs(side-.32-.38*v))*smoothstep(-.4,.15,v);
    float crest=sin(dist*22.-f.eyeTime.w*11.)*exp(-1.9*abs(dist-.35));
    float fade=flow.w*step(flow.z+.013,surface)*saturate(speed*.28);
    return float3(d/max(.07,dist)*(.066*crest+.24*tail),tail+.31*max(0.,crest))*fade;
}

float3 sceneTint(float3 col,float2 uv) {
    float2 q=uv-.5;
    col*=1-.39*dot(q,q);
    col=(col-.34)*1.083+.34;
    col=lerp(col,col*float3(.89,.984,1.01),.26);
    return max(.0,col+f.state.z*float3(.042,.068,.064));
}
