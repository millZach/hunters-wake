// Root density is baked alongside the Blender model and stored in two spare
// channels of the face layer. The opposite longitudes share a lookup.
float undercoat(float3 rest) {
    float3 q=rest-float3(0,1.644,-.046);
    float a=atan2(abs(q.x),-q.z);
    float t=atan2(length(q.xz),q.y);
    float2 uv=float2(.0078125+.984375*a/3.14159265,min(.984,t/2.45));
    float2 field=reliefMap.Sample(wrapSampler,float3(uv,10)).ba;
    return lerp(field.x,field.y,smoothstep(-.0017,.0017,q.x));
}
float3 wetHair(Surface i,float3 n,float3 view,float3 sky,float occlusion,bool cap) {
    // The plaits sweep from the temples over the skull. Project their
    // flow onto the head tangent, then carry that direction with the rig.
    float3 d=unitOr(i.rest-float3(0,1.644,-.046),float3(0,1,0));
    float3 flow=unitOr(float3(0,-d.z,d.y),float3(0,0,1));
    float3 crosswise=cross(d,flow);
    float twist=sin(491.*dot(float3(.13,.81,.651),i.rest)+124.*i.rest.x);
    float4 strand=grainAt(i.rest*float3(2021,1743,1973));
    flow=normalize(flow+crosswise*((cap?.04:.28)*twist+.43*(strand.x-.5)));
    uint joint=4+(item.animation.z<0?21:item.animation.z>1.5?42:0);
    float3 T=normalize(mul((float3x3)item.model,mul((float3x3)f.bones[joint],flow)));
    float3 V=normalize(view+normalize(float3(.29,.93,.21)));
    float glint=saturate(dot(n,V));
    float longitudinal=dot(T,V);
    float narrow=exp(-109.*(longitudinal-.081)*(longitudinal-.081));
    float veil=exp(-28.*(longitudinal+.175)*(longitudinal+.175));
    float speck=smoothstep(.41,.88,strand.b);
    float edge=pow(1.-saturate(dot(n,view)),3.);
    float up=saturate(.49+.51*n.y);
    if(!cap && i.uv.x>.002) {
        // The Blender ribbons store circumference in (.003,.036) and
        // arc length in V. Recover a tangent on the deformed head. The
        // highlight turns with each individual crossing, even in motion.
        float2 uv=float2((i.uv.x-.003)/.033,i.uv.y);
        float2 dx=ddx(uv),dy=ddy(uv);
        float3 across=ddx(i.pos)*dy.x-ddy(i.pos)*dx.x;
        across*=dot(across,T)<0.?-1.:1.;
        T=unitOr(across,T);
        float width=max(abs(dx.x),abs(dy.x));
        float2 st=uv*float2(123.,48.);
        float4 fibers=grain4(st+float2(21.,31.));
        float4 bundles=grain4(uv*float2(43.,12.)+float2(.64,13.));
        float wave=sin(6.2831853*(uv.x*19.+.067*sin(uv.y*86.)));
        float strands=lerp(.5,fibers.r,1.-smoothstep(.006,.026,width));
        float ridges=wave*(1.-smoothstep(.019,.068,width));
        float shift=.039*(bundles.g-.5)+.077*(strands-.5)+.028*ridges;
        float response=dot(T,V)+shift;
        float root=exp(-57.*(response-.079)*(response-.079));
        float lift=exp(-14.*(response+.232)*(response+.232));
        float melanin=.45+.327*strands+.148*ridges+.377*bundles.r;
        float facing=saturate(dot(n,view));
        float wt=(.19+.38*glint+.37*glint*glint)*(.29+.71*up)*(.32+.68*facing);
        float3 thread=toLinear(i.color)*(.257+.424*up)*melanin;
        float3 body=float3(.082,.051,.033)*lift;
        float3 wet=float3(.219,.212,.203)*root*glint*glint;
        float3 rim=sky*(.007+.053*edge)*(.43+.54*strands);
        return (thread+rim+(body+wet)*wt*(.17+.81*melanin))*occlusion;
    }
    float3 color=cap?float3(.095,.067,.059):i.color;
    float3 diffuse=toLinear(color)*(.19+.43*up)*(.53+.84*strand.g);
    float shine=(.29*narrow+.083*veil)*glint*glint;
    shine+=pow(glint,38.)*(.044+.263*speck);
    float3 spec=float3(.93,.924,.907)*shine*(.15+.83*strand.r)*(.32+.68*up);
    spec+=sky*(.013+.091*edge)*(.23+.76*speck);
    return (diffuse+spec*(cap?.192:1.06))*occlusion;
}
