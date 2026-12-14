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
    float3 color=cap?float3(.095,.067,.059):i.color;
    float3 diffuse=toLinear(color)*(.19+.43*up)*(.53+.84*strand.g);
    float shine=(.29*narrow+.083*veil)*glint*glint;
    shine+=pow(glint,38.)*(.044+.263*speck);
    float3 spec=float3(.93,.924,.907)*shine*(.15+.83*strand.r)*(.32+.68*up);
    spec+=sky*(.009+.052*edge)*(.22+.78*speck);
    return (diffuse+spec*(cap?.236:.814))*occlusion;
}
