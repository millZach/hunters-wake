// The top tile is the centimetre-scale station survey. The second
// covers the playable island. Both are built once when the map loads.
float4 shoal(float2 q) {
    float2 uv=clamp(q/float2(600.,800.)+.5,.5/1024.,1.-.5/1024.);
    float4 survey=shoreline.SampleLevel(clampSampler,float2(uv.x,.5+.5*uv.y),0);
    return survey*float4(8.,49.8046875,49.8046875,8.)-float4(5.,0.,0.,5.);
}
float outsidePort(float2 q) {
    if(f.field.w<.5)return 0.;
    float2 eye=abs(f.eyeTime.xz-float2(2,-2));
    float2 wharf=abs(q-float2(2,-2));
    return smoothstep(24.,46.,max(eye.x,eye.y))*smoothstep(26.,47.,max(wharf.x,wharf.y));
}

// Each band returns height and the two horizontal derivatives in metres.
// The dispersion of each component follows its own wavelength. All use
// world coordinates, including when the grid recentres on the camera.
float3 band(float2 p,float time,float4 kx,float4 kz,float4 omega,float4 amp) {
    float4 phase=p.x*kx+p.y*kz-time*omega;
    float4 s,c;
    sincos(phase,s,c);
    return float3(dot(s,amp),dot(c,kx*amp),dot(c,kz*amp));
}
struct SeaState {
    float height;
    float2 slope;
    float offshore,beach,front,depth;
};
SeaState seaAt(float2 p,float4 bed,float time) {
    float open=1.-smoothstep(2.6,42.,bed.g);
    float depth=f.screen.z-bed.r;
    float front=-.745*bed.b-2.379*time+.982*sin(.259*p.y-.211*p.x-.544*time)
              +1.167*sin(.116*p.x+.188*p.y-.357*time)+.18*sin(p.x-.711*p.y-.83*time);
    float shore=open*(1.-smoothstep(1.37,3.43,depth))*(1.-smoothstep(7.8,16.,bed.b));
    float3 low=band(p,time,float4(.307,.312,.761,-.428),float4(-.14,-.431,.235,-.642),
                    float4(1.819,2.284,2.795,2.75),float4(.102,.073,.051,.042));
    float3 waves=band(p,time,float4(.784,1.358,1.683,.619),float4(-.962,-.212,-.956,2.271),
                    float4(3.489,3.672,4.357,4.805),float4(.036,.027,.019,.013));
    float strength=.951+.141*sin(.113*p.x+.167*p.y-.327*time)+.117*sin(.151*p.x-.297*p.y-.526*time);
    float lift=lerp(.074,.54+.46*smoothstep(-.1,1.68,depth),open)*strength;
    // Long deep-water swell steepens in the last few metres. Give the
    // cross sea a separate period so the wave groups can overtake it.
    float3 ocean=band(p,time,float4(.194,.079,.31,.52),float4(-.112,-.161,-.083,-.074),
                      float4(1.483,1.327,1.774,2.27),float4(.155,.114,.071,.034));
    float3 swell=low+waves+ocean*open*smoothstep(.14,2.87,depth);
    float wind=saturate(f.sun.w*.766);
    swell*=lift*(1.044+.438*wind)*(1.+.379*open);
    float steep=.034+swell.x;
    float skew=lerp(.816,.58,open);
    swell.yz*=1.+steep*(2.*skew);
    swell.x+=skew*steep*steep-.032*open;
    float breaker=sin(front)+.254*sin(2.*front-.68);
    SeaState sea;
    // Keep within the displacement budget used to cull the planar pass.
    float body=swell.x+.209*shore*breaker;
    float limit=lerp(7.151,1.254,open*smoothstep(-.43,2.,depth));
    float compress=rsqrt(1.+limit*body*body);
    sea.height=body*compress;
    sea.slope=swell.yz*(compress*compress*compress);
    sea.offshore=open;sea.beach=shore;sea.front=front;sea.depth=depth;
    return sea;
}

SeaState seaAt(float2 p,float4 bed) {
    return seaAt(p,bed,f.eyeTime.w);
}
