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
        float2 u=float2(p.x,i.uv.x*9.);
        float2 phase=float2(-clock*1.54,.24*sin(p.x*.38));
        float4 rock=grain4(p.xz*3.27);
        float2 shift=.24*(rock.gb-.5);
        float4 river=grain4((u+phase+shift)*float2(3.1,7.81));
        float4 chop=grain4((u+phase*1.41+river.rg*.128)*float2(11.5,24.));
        float lap=bandNoise((u+phase*.872)*float2(1.72,3.4)+chop.gr*.39);
        float3 N=normalize(n+float3(.47*river.x+.21*chop.r-.34,0,.48*river.g+.23*chop.b-.355));
        float3 r=reflect(-view,N);
        float face=saturate(dot(N,view));
        float fres=.066+.83*pow(1.-face,4.);
        float sunlight=visibility(p,n);
        float inPool=1.-smoothstep(4.,12.,length((p.xz-float2(-120.,72.))*float2(.93,1.24)));
        float3 sky=toDisplay(radiance(r));
        float3 forest=lerp(float3(.056,.127,.113),float3(.238,.336,.301),rock.b);
        float3 reflected=lerp(forest,sky,smoothstep(.017,.606,r.y));
        float3 dark=lerp(float3(.044,.071,.082),float3(.222,.281,.232),.48*river.g+.52*rock.a);
        float edge=smoothstep(.276,.482,abs(i.uv.x-.5));
        float bank=smoothstep(.44,.83,.74*rock.b+.26*rock.a);
        float white=smoothstep(.649,.816,lap+.067*edge+.35*inPool+.067*bank+.154*chop.r-.096);
        float riffle=smoothstep(.646,.84,.557*river.r+.339*rock.b+.22*chop.g);
        float3 base=lerp(dark*(.67+.59*rock.g),reflected,fres+.193+riffle*.375);
        base+=.114*pow(max(0.,dot(r,f.sun.xyz)),9.);
        base+=float3(.913,.87,.74)*.142*pow(riffle,3.);
        col=lerp(base,float3(.698,.792,.762),white*(.63+.36*chop.b));
        col+=pow(saturate(dot(r,f.sun.xyz)),44.)*.18;
        col*=.68+.46*sunlight;
    }
    return fogAt(p,col,depth);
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
