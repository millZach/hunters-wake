#include "common.hlsli"

struct InVertex {
    [[vk::location(0)]] float3 p:POSITION;
    [[vk::location(1)]] float3 n:NORMAL;
    [[vk::location(2)]] uint rgb:COLOR0;
    [[vk::location(3)]] uint kind:TEXCOORD0;
    [[vk::location(4)]] uint4 joints:BLENDINDICES0;
    [[vk::location(5)]] float4 weights:BLENDWEIGHT0;
    [[vk::location(6)]] float2 uv:TEXCOORD1;
};
struct Surface {
    float4 h:SV_Position;
    float3 pos:TEXCOORD0;
    float3 normal:TEXCOORD1;
    float3 rest:TEXCOORD3;
    float3 restNormal:TEXCOORD4;
    float2 uv:TEXCOORD5;
    float3 color:COLOR0;
    float openness:TEXCOORD6;
    nointerpolation uint kind:TEXCOORD2;
};
struct Grip {float4 fold,foldNormal,grasp,graspNormal;};
[[vk::binding(21,0)]] StructuredBuffer<Grip> grips;
// Match gripLane() in content.hpp. The scutes sharing the wrist bone
// keep their atlas UVs. The hand skin uses this lane for a one-based key.
uint gripIndex(InVertex v) {
    uint joint=v.joints.x;
    if(item.animation.y!=2 || !(joint==8 || joint==12 || (v.kind==31 && (joint==7 || joint==11))))return 0;
    uint2 halves=uint2(round(v.uv*65535.));
    return halves.x|(halves.y<<16);
}
void graspPose(inout float3 p,inout float3 n,uint index,float amount) {
    uint count,stride;
    grips.GetDimensions(count,stride);
    if(!index || index>count)return;
    Grip g=grips[index-1];
    float t=2.*saturate(-amount);
    bool first=t<=1.;
    if(!first)t-=1.;
    p=lerp(first?p:g.fold.xyz,first?g.fold.xyz:g.grasp.xyz,t);
    float3 a=first?n:g.foldNormal.xyz,b=first?g.foldNormal.xyz:g.graspNormal.xyz;
    float3 normal=lerp(a,b,t);
    float len2=dot(normal,normal);
    n=len2>1.e-8?normal*rsqrt(max(len2,1.e-8)):(t<.5?a:b);
}
// Roll the digit chains around two knuckles, keeping the thumb and the
// palm stable. The same motion casts shadows and follows recall echoes.
void knuckle(inout float3 p,inout float3 n,float2 center,float angle) {
    float s,c;
    sincos(angle,s,c);
    float2x2 rot=float2x2(c,s,-s,c);
    p.xy=center+mul(rot,p.xy-center);
    n.xy=mul(rot,n.xy);
}
void fingers(inout float3 p,inout float3 n,uint joint,uint index) {
    bool alien=item.animation.y==2;
    float amount=item.animation.z>1.5?f.grip.z:(item.animation.z<0?f.grip.y:f.grip.x);
    if(alien && amount<0 && index) {
        graspPose(p,n,index,amount);
        return;
    }
    if((joint!=8 && joint!=12) || amount<.001)return;
    float side=sign(p.x);
    float x=abs(p.x),y=p.y;
    if(alien) {
        if(y>=.592)return;
        // The distal finger pads curl past the thumb in X and Z. Only
        // isolate the thumb between the web and its tip, never below it.
        float u=smoothstep(.52,.59,y);
        float thumb=smoothstep(.47,.495,y)*(1.-smoothstep(.333-.014*u,.34+.019*u,x));
        float curl=amount*(1.-.92*thumb);
        // Rotate in the plane perpendicular to the slanted knuckle row.
        // The four long fingers have a common hinge across the palm.
        const float a=.738,b=0.674800711;
        float2x2 frame=float2x2(a*side,-b,b*side,a);
        p.xz=mul(frame,p.xz);n.xz=mul(frame,n.xz);
        knuckle(p,n,float2(.379,.475),.399*curl*(1.-smoothstep(.438,.512,y)));
        knuckle(p,n,float2(.367,.560),.315*curl*(1.-smoothstep(.516,.592,y)));
        p.xz=mul(p.xz,frame);n.xz=mul(n.xz,frame);
    } else {
        if(y>=.795)return;
        float thumb=smoothstep(.752,.78,y)*(1.-smoothstep(.237,.252,x));
        float curl=amount*side*(1.-thumb);
        knuckle(p,n,float2(.235*side,.745),.453*curl*(1.-smoothstep(.72,.769,y)));
        knuckle(p,n,float2(.255*side,.772),.375*curl*(1.-smoothstep(.749,.795,y)));
    }
}
void skin(inout float3 p,inout float3 n,uint4 joints,float4 weights,uint index) {
    if(item.animation.y!=1 && item.animation.y!=2)return;
    fingers(p,n,joints.x,index);
    if(item.animation.z<0)joints+=21;
    else if(item.animation.z>1.5)joints+=42;
    weights/=max(1.e-6,dot(weights,1.));
    float4x4 blend=f.bones[joints.x]*weights.x+f.bones[joints.y]*weights.y
                  +f.bones[joints.z]*weights.z+f.bones[joints.w]*weights.w;
    p=mul(blend,float4(p,1)).xyz;
    n=mul((float3x3)blend,n);
}
float needleTip(float2 uv) {
    // Full boughs point right in the lower atlas, individual twigs up.
    return saturate(uv.y>.5?(uv.x-.296875)/.671875:(.44-uv.y)*2.45);
}
void bend(inout float3 p,InVertex v) {
    // Slide the rigid shutter out of the runner. Keep the concealed
    // section underneath the guide, including in the shadow pass.
    if(item.animation.y==12)p.z=min(p.z+item.animation.z,-.007);
    // Draw the plates up from inside the frame as the central lock turns.
    // The same positions are used for reflections and both shadow views.
    if(item.animation.y==4 && (v.kind==57 || v.kind==38)) {
        float delay=.031+.361*saturate(v.p.y*.61);
        float emerge=smoothstep(delay,delay+.484,item.animation.w);
        if(abs(v.p.x)>1.15)p.x*=.904+.096*emerge;
        else p.z*=.78+.22*emerge;
        p.y-=.106*(1.-emerge)*saturate(p.y*5.);
    }
    if((v.kind==30 || v.kind==56) && v.p.y>1.19 && item.animation.y==2) {
        // Soft cartilage at the free edge, rigid where it meets the skull.
        // Pressure follows actual world motion. Apply to both the membrane
        // and its drops, including in reflections and both shadow views.
        bool echo=item.animation.z>1.5;
        float2 velocity=echo?f.departure.xy:(item.animation.z<0?f.localFlow.xy:f.flow.xy);
        float2 opposite=-velocity/max(1.,length(velocity));
        float stream=smoothstep(0.,7.2,length(velocity));
        float spread=smoothstep(.127,.323,abs(v.p.x));
        float w=max(.85*spread,1.-smoothstep(1.305,1.656,v.p.y))*smoothstep(1.19,1.268,v.p.y);
        float falloff=w*w;
        float side=sign(v.p.x);
        float clock=echo?f.departure.z:f.eyeTime.w;
        float phase=clock*2.014+3.25*v.p.z+1.72*abs(v.p.x);
        phase+=side*(.41+.29*sin(1.19*clock+v.p.z*3.4));
        float ripple=sin(phase*2.7+v.p.z*9.54+v.p.y*4.62);
        float3 motion=mul(float3(opposite.x,0,opposite.y),(float3x3)item.model);
        float flare=echo?0.:f.mantle.z;
        float wave=.0096*sin(phase)+.0031*ripple+.0106*stream+.025*flare;
        p+=falloff*(motion*.032*stream+float3(sign(v.p.x)*wave,.72*wave+.013*stream,.0043*ripple-.007*flare));
        return;
    }
    if(v.kind==44 || v.kind==45) {
        float gust=sin(f.eyeTime.w*1.97+p.x*.52+.29*p.z)+.47*sin(3.7*f.eyeTime.w+p.z*2.6);
        float tip=v.kind==44?1.-saturate(v.uv.y):saturate(v.uv.y);
        p.xz+=float2(.015,-.011)*gust*tip;
        return;
    }
    if(v.kind!=32)return;
    float gust=sin(f.eyeTime.w*1.56+p.x*.42+p.z*.32)+.4*sin(f.eyeTime.w*2.34+p.y*1.85+p.z);
    float tip=needleTip(v.uv);
    p.xz+=float2(.032,.011)*gust*tip;
}
// The lid margins share a curve with the sculpted tear line. Keep each
// cornea behind the closing lids through a blink or a confirmed flinch.
// Same two margins as face_detail. xy is the lower and upper rim in
// metres at rest. z and w are the arch and position along the eyelid.
float4 eyeRim(float x) {
    float t=saturate((abs(x)-.01746)/.02894);
    float arch=pow(saturate(sin(3.14159265*t)),.82);
    float center=1.6317+.00315*t+.00037*sign(x)*t;
    float skew=sin(t*6.283185);
    return float4(center-.00404*arch+.00028*skew,
                  center+.00536*arch+.00066*skew,arch,t);
}
float eyeClosure() {
    float phase=fmod(f.eyeTime.w+1.751,9.44);
    float span=min(abs(phase-1.91),abs(phase-6.17));
    // Hold the gaze through the end of a trace. A confirmed flinch
    // still closes the lids even if the player is holding focus.
    float lock=smoothstep(.23,.72,max(f.interaction.x,-f.kestrel.w));
    return max((1.-smoothstep(.016,.102,span))*(1.-lock),saturate(f.kestrel.w));
}
float2 fixation(float3 p) {
    float focus=max(saturate(-f.kestrel.w),smoothstep(.04,.86,f.interaction.x));
    float clock=f.eyeTime.w;
    float glance=tanh(3.*sin(clock*1.41+.23*sin(clock*4.17)));
    float side=sign(p.x);
    // Aim at the same finite point, with smaller searching saccades under
    // attention. Keep highlights, shadow and pigment on the same eyeball.
    float2 aim=float2(glance*lerp(.00086,.00019,focus)-side*.00021,
                       .00022*sin(2.42*clock))+float2(.00978,.00639)*f.kestrel.xy;
    // The arch rises into the outer corner. Keep the pupil centred
    // behind it on a wide turn, even when the head tips down.
    float depression=.0015*smoothstep(.25,.62,abs(f.kestrel.x));
    return float2(side*(.03173+.00064*f.field.x),1.63407+.000069*side-depression)+aim;
}
void expression(inout float3 p,inout float3 n,uint kind,float2 anchor) {
    if(item.animation.y!=1||p.y<1.517||p.z>-.073)return;
    if(kind!=59 && (kind<24 || kind>26))return;
    const float clock=f.eyeTime.w;
    float focus=max(saturate(-f.kestrel.w),smoothstep(.07,.9,f.interaction.x));
    float threat=f.kestrel.z, recoil=saturate(f.kestrel.w);
    float blink=eyeClosure();
    float side=sign(p.x);
    // The lash root rides the lid. Rotate its full length as a unit,
    // instead of leaving the tips above the margin during a blink.
    float3 fiber=0;
    if(kind==59) {
        float x0=side*(.01746+.02894*anchor.x);
        float3 root=float3(x0,eyeRim(x0).y,anchor.y/32.-.157);
        fiber=p-root;
        p=root;
        float s,c;
        sincos(-1.071*blink,s,c);
        float2x2 roll=float2x2(c,-s,s,c);
        fiber.yz=mul(roll,fiber.yz);
        n.yz=mul(roll,n.yz);
    }
    float x=abs(p.x);
    float y=p.y;
    float2 eye=float2(x-.0312,y-1.6332);
    float4 rim=eyeRim(p.x);
    float bottom=rim.x,top=rim.y,arch=rim.z,across=rim.w;
    float aperture=kind==26?1.:(1.-smoothstep(.0146,.0166,abs(eye.x)));
    float seam=lerp(bottom,top,.263);
    float v=saturate((y-bottom)/max(.000031,top-bottom));
    float margin=lerp(bottom,top,v);
    float falloff=1.-smoothstep(.00028,.0051,abs(y-margin));
    if(kind==25)falloff=1.-smoothstep(.0021,.0056,abs(y-margin));
    float openness=(-.00038+.00063*threat-.00055*focus+.00028*side+.00017*sin(1.33*clock))*arch;
    openness-=(.00015+.00019*focus)*sin(3.14159265*across*2.)*arch;
    // A more guarded resting gaze for Rook. The cornea follows both
    // rims, leaving the hinge and full blink identical for both hunters.
    openness-=.00081*f.field.x*arch;
    float squint=-.00017+.00031*focus+.00052*threat+.00033*f.field.x;
    float watch=lerp(squint*arch,openness,v)+.0024*f.kestrel.y*arch;
    p.y+=lerp(watch,seam-margin,blink)*falloff*aperture;
    p.z+=(kind==26?.0021:-.00112)*arch*blink*falloff*aperture;
    if(kind==59) {p+=fiber;return;}

    // The upper lid rolls over the cornea. Its normals unroll with the
    // skin, or the entire closed lid inherits the shadow of the brow.
    if(kind==24 && blink>.001 && y>top-.0003 && y<top+.0053) {
        float t=saturate((y-top)/max(.0001,.00518*sqrt(arch)));
        float lid=blink*aperture*smoothstep(0.,.45,arch)*(1.-smoothstep(.61,.94,t));
        float3 bulge=normalize(float3(side*(.19+.47*(2.*across-1.)),-.19+.99*t,-1.));
        p.z-=.00123*sin(3.14159*t)*lid;
        n=normalize(lerp(n,bulge,.96*lid));
    }

    // Gather the inner brow at focus and lift it just before contact.
    float ridge=smoothstep(.0064,.0118,eye.y)*(1.-smoothstep(.017,.034,eye.y));
    float inside=1.-smoothstep(.018,.048,x);
    float sweep=1.-smoothstep(.047,.066,x);
    float asymmetry=side*(.00024+.00067*sin(1.11*clock));
    float gather=.00092+focus*.00165+threat*.00218+recoil*.00213+.0006*f.field.x;
    p.y+=ridge*sweep*(asymmetry+.00033*sin(1.84*clock)-.00067*blink+
                      .00281*threat*(1.-inside)-gather*inside);
    p.x-=side*gather*ridge*sweep*smoothstep(.002,.02,x);
    // Pinch the two brow heads without displacing the tear line.
    // The glabella pushes forward as the brows descend together.
    float knot=exp(-pow((x-.0084)*137.,2.)-pow((y-1.649)*106.,2.));
    p.z-=gather*(.266*knot+.114*ridge*inside);
    // Arch the outside of the brow, leaving the tear duct in its socket.
    p.y+=.00115*ridge*sweep*(.5-inside+.21*side)-.00053*knot;
    float cheek=smoothstep(.014,.031,x)*(1.-smoothstep(.038,.063,x));
    cheek*=smoothstep(1.587,1.611,y)*(1.-smoothstep(1.615,1.631,y));
    p.y+=cheek*(.00036+.00196*threat+.00242*recoil);
    p.z-=cheek*(.00083+.00076*threat+.00112*recoil);
    p.x+=side*.00143*cheek;

    // Rotate the lower lip and chin together. Keep the upper lip attached
    // at the nose. Corner tension leads the release of the jaw.
    float lower=(1.-smoothstep(.015,.045,x))*(1.-smoothstep(1.5637,1.5695,y));
    float corner=exp(-pow((x-.022)*132.,2)-pow((y-1.569)*149.,2));
    float breath=.5+.5*sin(2.91*clock+.24*sin(2.4*clock));
    float tension=threat*(1.-recoil);
    float jaw=( .00032*breath+.00165*tension+.00311*recoil)*(1.-.84*focus);
    p.y-=lower*jaw*smoothstep(1.518,1.539,y);
    p.z+=lower*jaw*.41;
    p.x+=side*corner*(.00032+.00169*threat+.00104*recoil);
    p.y+=.00058*exp(-pow(x*157.,2)-pow((y-1.569)*232.,2));
    p.y+=corner*(-.00061-.00105*focus-.00113*threat+.00061*side+.00022*sin(clock*2.4));
}
// A single skinned limb follows the shoulder or hip model transform.
// The elbow and carpus bend inside the mesh, preserving seam normals.
// These angles are also used for the depth-only sun and reflection passes.
void flexLimb(inout float3 p,inout float3 n) {
    bool cat=item.animation.y==.375;
    bool ratchet=item.animation.y==.25;
    if((item.animation.y!=.5&&!cat&&!ratchet) || (all(item.animation.zw==0.) && (!cat||all(item.limb==0.))))return;
    if(cat && item.animation.z>1.5) {
        if(item.animation.z>3.) {
            // Weight the tip more heavily than the base so its turn trails
            // the pelvis. Both colour and shadow use this rest-space arc.
            float phase=item.animation.w-(p.z-.81)*1.58;
            float reach=smoothstep(.827,2.07,p.z+.27*max(p.y-.442,0.));
            float sn,cs;sincos(.376*reach*sin(phase),sn,cs);
            float2x2 turn=float2x2(cs,sn,-sn,cs);
            float2 base=float2(0.,.825);
            p.xz=base+mul(turn,p.xz-base);
            p.y+=.073*reach*sin(phase*.83-.769);
            n.xz=mul(turn,n.xz);
        }
        return;
    }
    bool fore=p.z<0.;
    if(cat) {
        // Return the upper edge of the moving scapula to the rib cage.
        // Inverse-transform into leg space, leaving the lower pad solve intact.
        float2 pivot=fore?float2(.824,-.530):float2(.753,.614);
        float2 top=p.yz-pivot-item.limb.yz;
        float st,ct;sincos(-item.limb.x,st,ct);
        float2x2 unwind=float2x2(ct,-st,st,ct);
        float tether=smoothstep(pivot.x-.127,pivot.x+.222,p.y);
        tether*=lerp(.62,1.,1.-smoothstep(.108,.31,abs(p.x)));
        p.yz=lerp(p.yz,pivot+mul(unwind,top),tether);
        n.yz=lerp(n.yz,mul(unwind,n.yz),tether);

        // The digits gather in flight and splay against the ground. Weight
        // the tips furthest from the wrist. The planted pad stays unchanged.
        float2 center=fore?float2(.232,-.747):float2(.191,.747);
        float forward=center.y-p.z;
        float lift=item.limb.w*smoothstep(.007,.143,forward)*(1.-smoothstep(.111,.163,p.y));
        p.x-=(p.x-sign(p.x)*center.x)*.19*lift;
        float curl=.461*lift;
        float a,b;sincos(curl,a,b);
        float2x2 fold=float2x2(b,-a,a,b);
        float2 joint=float2(.056,center.y-.058);
        p.yz=joint+mul(fold,p.yz-joint);
        n.yz=mul(fold,n.yz);
    }
    float2 elbow=ratchet?(fore?float2(.467,-.177):float2(.513,.731)):
                 cat?(fore?float2(.510,-.369):float2(.503,.496)):
                     (fore?float2(.531,-.380):float2(.55,.528));
    float2 wrist=ratchet?(fore?float2(.219,-.594):float2(.337,1.153)):
                 cat?(fore?float2(.162,-.649):float2(.164,.847)):
                     (fore?float2(.160,-.514):float2(.186,.687));
    float2 bend=item.animation.zw*(1.-smoothstep(float2(elbow.x-.094,wrist.x-.052),
                                                 float2(elbow.x+.105,wrist.x+.057),p.yy));
    if(ratchet) {
        // The heavy wrist and elbow turn as rigid bearings. Blend over
        // the flexible coupling beside the bearing, not across its face.
        if(fore) {
            bend.x=item.animation.z*smoothstep(.015,.118,elbow.y-p.z+1.16*(elbow.x-p.y));
            bend.y=item.animation.w*smoothstep(.041,.119,wrist.y-p.z+1.05*(wrist.x-p.y));
        } else {
            // On a folded rear leg much of the shank is at hock height.
            // It follows the knee until the foot actually turns downward.
            bend.x=item.animation.z*smoothstep(-.085,.107,elbow.x-p.y+.33*(p.z-elbow.y));
            bend.y=item.animation.w*smoothstep(-.037,.074,wrist.x-p.y-.35*max(0.,wrist.y-p.z-.056));
        }
    }
    float2 sn,cs;sincos(bend,sn,cs);
    float2x2 wristTurn=float2x2(cs.y,-sn.y,sn.y,cs.y);
    float2x2 elbowTurn=float2x2(cs.x,-sn.x,sn.x,cs.x);
    p.yz=wrist+mul(wristTurn,p.yz-wrist);
    p.yz=elbow+mul(elbowTurn,p.yz-elbow);
    n.yz=mul(elbowTurn,mul(wristTurn,n.yz));
}
Surface transformSurface(InVertex v,bool hunter) {
    Surface o;
    float3 p=v.p,n=v.n;
    float2 chart=v.uv;
    if(hunter) {
        uint index=gripIndex(v);
        if(index)chart=0;
        expression(p,n,v.kind,chart);
        if(v.kind==59)chart=0;
        // The moving aperture clips a rigid circular iris. Keep the eye's
        // coordinates after expression, before the rig turns the head.
        if(v.kind==26)chart=p.xy;
        skin(p,n,v.joints,v.weights,index);
    } else flexLimb(p,n);
    bend(p,v);
    if(hunter && item.animation.z>1.5) {
        float age=item.animation.w;
        float3 away=normalize(p-float3(.0,.76,.0)+.00001);
        p+=age*age*(float3(0,.31,0)+away*(.11+.059*sin(p.y*53.)));
    }
    o.pos=mul(item.model,float4(p,1)).xyz;
    float3 projected=o.pos;
    if(item.animation.x>2.5)projected.y=2.*f.beacon.y-o.pos.y;
    o.h=mul(item.animation.x==1. ? f.mirrorProj:f.viewProj,float4(projected,1));
    o.normal=normalize(mul((float3x3)item.model,n));
    o.color=float3((v.rgb>>16)&255,(v.rgb>>8)&255,v.rgb&255)/255.;
    o.openness=(v.rgb>>24)/255.;
    o.kind=v.kind==59?25:v.kind;o.uv=chart;o.rest=v.p;o.restNormal=v.n;
    return o;
}
Surface sceneVS(InVertex v) {return transformSurface(v,true);}
// Start the sleeve behind the elbow, where the arm meets the shoulder.
// Keep this height in step with Visibility::partition.
float shoulderLine() {return item.animation.y==1?1.395:1.29;}
// Clip the local collar in rest space so the hands can use early depth.
Surface handsVS(InVertex v,out float neckline:SV_ClipDistance0) {
    neckline=shoulderLine()-v.p.y;
    return transformSurface(v,true);
}
// Keep a single object-space tree mesh per species and detail range.
struct Planted {float4 root;float4 turn;float4 grade;};
[[vk::binding(20,0)]] StructuredBuffer<Planted> forest;
float3 growAt(inout float3 p,inout float3 n,uint id) {
    if(item.animation.y>=0.)return 1.;
    Planted tree=forest[id];
    float2x2 spin=float2x2(tree.turn.x,tree.turn.y,-tree.turn.y,tree.turn.x);
    bool river=tree.turn.w<0. && tree.grade.x>0.;
    if(river) {
        // The centre of the scanned stone sits behind its apron. Narrow
        // the foot and spread the upper bedding on the steeper reaches.
        float shelf=tree.grade.y;
        float2 size=float2(tree.grade.x+.058*shelf,1.68-.83*tree.grade.x);
        p.xz=(p.xz+float2(.103,.165))*size;
        n.xz/=size;
        float shoulder=smoothstep(.06,.49,p.y);
        p.xz*=lerp(.8,1.,shoulder);
        float fall=1.-shoulder;
        p.y-=fall*(.18+.32*shelf);
        // A dipped plane truncates the upstream face, as on the ledges.
        float plane=.965+.108*tree.turn.y+.213*p.x-.176*p.z;
        float cut=shelf*smoothstep(-.11,.11,p.y-plane);
        p.y-=max(0.,p.y-plane)*cut;
        n=lerp(n,float3(-.213,1.,.176),cut*.84);
    }
    p.xz=mul(spin,p.xz);
    if(tree.turn.w>0.) {
        // Leave each trunk upright and the crown clear of the ground.
        // Roots follow the same triangular height field as the motor.
        float bed=dot(max(float4(p.xz,-p.xz),0.),tree.grade);
        float flare=1.-smoothstep(.17,.59,p.y);
        float crown=smoothstep(1.5,6.4,p.y);
        p.y+=flare*(bed-.034*length(p.xz))+.75*crown*(1.-tree.turn.w);
        p.xz*=lerp(1.,tree.turn.w,crown);
    } else if(tree.turn.w==0.) {
        // Roots and litter follow the slope. Only the raised edges of a
        // blade can bend. Also runs in the depth-only shadow pipeline.
        float height=p.y;
        p.y+=dot(max(float4(p.xz,-p.xz),0.),tree.grade);
        if(height>.08 && any(tree.grade)) {
            float2 world=p.xz*tree.root.w+tree.root.xz;
            float breeze=sin(f.eyeTime.w*1.97+world.x*.52+.29*world.y);
            p.xz+=float2(.025,-.014)*breeze*smoothstep(.08,.46,height);
        }
    }
    n.xz=mul(spin,n.xz);
    if(tree.turn.w<0.) {
        // Change the tilt of the upper bedding without moving the stone's
        // footing. Apply the same shear to the shadow, inverse to normals.
        float2 tilt=.143*tree.turn.xy+float2(.041,-.026);
        if(river)tilt=float2(-.054-.126*tree.grade.y,.184*tree.turn.y);
        float lift=-tree.turn.w;
        p.y=p.y*lift+dot(tilt,p.xz);
        n.y/=lift;
        n.xz-=n.y*tilt;
        n=normalize(n);
    }
    p=p*tree.root.w+tree.root.xyz;
    return tree.turn.z;
}
// The main fan stays intact. On subsidiary sprays, narrow the visible
// portion of the atlas around its midrib as the observer moves away.
// Keep the wind phase in world space and the same mask in every pass.
void needleWidth(inout InVertex v,uint id) {
    if(v.kind==32 && v.uv.y<.5 && item.animation.y<0.) {
        float width=forest[id].grade.x;
        v.uv.x=.123+(v.uv.x-.123)/max(.0001,width);
    }
}
Surface woodlandVS(InVertex v,uint id) {
    needleWidth(v,id);
    if(v.kind==5)v.uv=float2(length(v.p.xz),v.p.y);
    float3 shade=growAt(v.p,v.n,id);
    Surface s=transformSurface(v,false);
    s.color*=shade;
    // A scanned rock has its own albedo map. Keep its UVs intact and
    // use the free tint channels for the shoreline and bedding.
    if(v.kind==43 && item.animation.y<0. && forest[id].grade.x>0.) {
        Planted rock=forest[id];
        float water=rock.grade.z+(v.p.x-rock.root.x)*rock.grade.w;
        s.color=float3(v.p.y-water,rock.grade.y,-1.);
    }
    return s;
}
Surface sceneryVS(InVertex v,uint id:SV_InstanceID) {return woodlandVS(v,id);}
struct ShadowVertex {
    float4 h:SV_Position;
    float2 uv:TEXCOORD0;
    nointerpolation uint kind:TEXCOORD1;
};
// Rigid station casters never need bones, wind or an alpha mask.
float4 solidSunVS([[vk::location(0)]] float3 position:POSITION,uint id:SV_InstanceID):SV_Position {
    float3 unused=0;
    growAt(position,unused,id);
    flexLimb(position,unused);
    return mul(item.animation.x>1.5?f.closeSun:f.sunProj,mul(item.model,float4(position,1)));
}
ShadowVertex shadowVS(InVertex v,uint id:SV_InstanceID) {
    needleWidth(v,id);
    growAt(v.p,v.n,id);
    float3 p=v.p,n=v.n;
    uint index=gripIndex(v);
    if(index)v.uv=0;
    expression(p,n,v.kind,v.uv);
    skin(p,n,v.joints,v.weights,index);
    flexLimb(p,n);
    bend(p,v);
    ShadowVertex o;
    o.h=mul(item.animation.x>1.5?f.closeSun:f.sunProj,mul(item.model,float4(p,1)));
    o.uv=v.uv;o.kind=v.kind;
    return o;
}
float4 needles(float2 uv) {
    // Larger mips would mix unrelated islands of the twig atlas.
    float2 dx=ddx(uv),dy=ddy(uv);
    float footprint=max(length(dx),length(dy))*1024.;
    const bool bough=uv.y>.5;
    float limit=min(1.,(bough?14.:23.)/max(footprint,.01));
    float4 twig=albedoMap.SampleGrad(wrapSampler,float3(uv,9),dx*limit,dy*limit);
    // The scanned twig shares an atlas with an opaque trunk. The last
    // centimetres of the stem taper between two white corners. Guard
    // the gap at coarse mip levels in camera, shadow and water views.
    float stem=smoothstep(.224,.427,uv.y);
    float center=lerp(.125,.137,stem);
    float span=lerp(.109,.025,stem);
    float edge=abs(uv.x-center);
    float shape=smoothstep(.027,.05,uv.y)*(1.-smoothstep(span-.015,span,edge));
    float edgeAlpha=lerp(.384,f.field.w>.5?.159:.243,smoothstep(1,34,footprint));
    // A large fan contains many sub-pixel gaps. Preserve them when
    // projecting an entire branch at a shallow angle.
    if(bough) {
        shape=1.;
        edgeAlpha=lerp(.403,.268,smoothstep(2.,38.,footprint));
    }
    clip(twig.a*shape-edgeAlpha);
    return twig;
}
float4 frond(float2 uv,uint kind) {
    float layer=kind==44?14.:15.;
    float2 dx=ddx(uv),dy=ddy(uv);
    float footprint=max(length(dx),length(dy))*1024.;
    float bound=min(1.,15./max(.01,footprint));
    float4 leaf=albedoMap.SampleGrad(wrapSampler,float3(uv,layer),dx*bound,dy*bound);
    clip(leaf.a-lerp(.39,.178,smoothstep(2.,29.,footprint)));
    return leaf;
}
void shadowPS(ShadowVertex i) {
    if(i.kind==55||i.kind==56)discard;
    if(i.kind==32)needles(i.uv);
    if(i.kind==44||i.kind==45)frond(i.uv,i.kind);
}
float coverShade(float3 p,float4 q) {
    float2 edge=max(abs(p.xz-q.xz)-float2(1.16,.34),0);
    return (1-.57*q.w*exp(-4*length(edge)-abs(p.y-q.y)*3));
}
struct Finish {
    float3 color;
    float3 normal;
    float occlusion;
    float roughness;
    float metal;
};
// The same weathering must follow a fold or a cheek through a turn.
// Interpolate two decorrelated slices in undistorted, metre-scale bind space.
float4 grainAt(float3 p) {
    float z=floor(p.z);
    float t=frac(p.z);
    float2 a=p.xy+float2(37,71)*z;
    return lerp(grain4(a),grain4(a+float2(37,71)),t*t*(3.-2.*t));
}
float leatherWear(float2 st) {
    // Stay within a single unseamed panel of the scanned hide.
    float2 uv=st*float2(.63,-1.073)+float2(.714,.227);
    float s=albedoMap.SampleGrad(wrapSampler,float3(uv,6),ddx(uv),ddy(uv)).r;
    return saturate((sqrt(max(s,0.))-.39)*4.31);
}
float3 unitOr(float3 v,float3 fallback) {
    return dot(v,v)<1.e-12?fallback:normalize(v);
}
// Rest-space triplanar detail across rounded or skinned surfaces. Project
// each normal through the deformed tangent frame before mixing directions.
void projectedLayer(float2 t,float2 dx,float2 dy,float3 px,float3 py,float layer,float amount,
                    inout float4 albedo,inout float4 detail,inout float3 bump) {
    if(amount<.004)return;
    float4 tint=albedoMap.SampleGrad(wrapSampler,float3(t,layer),dx,dy);
    float4 micro=reliefMap.SampleGrad(wrapSampler,float3(t,layer),dx,dy);
    albedo+=amount*tint;
    detail+=amount*micro;
    float handed=dx.x*dy.y-dy.x*dx.y<0?-1:1;
    float3 T=unitOr((px*dy.y-py*dx.y)*handed,float3(1,0,0));
    float3 B=unitOr((px*dy.x-py*dx.x)*handed,float3(0,0,1));
    bump+=amount*(T*(2.*micro.x-1.)+B*(2.*micro.y-1.));
}
#include "maritime.hlsli"
#include "groom.hlsli"
#include "pelt.hlsli"

// Four by five packed slices from the station cooker. Clamp each lookup
// inside its own texels. Interpolate in height to keep actors in the same
// irradiance field as their surroundings, even while climbing the stairs.
float4 skySlice(float2 cell,uint layer) {
    float2 tile=float2(layer&3,layer>>2);
    return skyField.SampleLevel(clampSampler,(cell+tile*float2(120,144))/float2(480,720),0);
}
float4 incomingSky(float3 p,float3 n) {
    float3 at=p+.226*n;
    float3 margin=float3(20.,6.61,24.)-float3(abs(at.x-3.),at.y,abs(at.z+2.));
    float interior=min(min(margin.x,margin.y),margin.z);
    const float4 unobstructed=float4(1.,.5,.5,1.);
    [branch]if(interior<=0.)return unobstructed;
    float2 xy=clamp((at.xz+float2(17.,26.))*3.,.5,float2(119.5,143.5));
    float y=clamp(3.*at.y-.5,0.,19.);
    uint layer=min((uint)y,18u);
    float4 exposure=lerp(skySlice(xy,layer),skySlice(xy,layer+1),y-float(layer));
    return lerp(unobstructed,exposure,smoothstep(0.,1.18,interior));
}

Finish scanned(Surface i,float3 n,float wetness,float depth,bool hunter) {
    uint k=i.kind;
    if(!hunter && (k==42||k==43)) {
        float3 tangent=0;
        float4 base=0,micro=0;
        projectedLayer(i.uv,ddx(i.uv),ddy(i.uv),ddx(i.pos),ddy(i.pos),
                       k==42?12.:13.,1.,base,micro,tangent);
        float3 dye=toDisplay(base.rgb);
        float gray=dot(dye,float3(.25,.66,.09));
        Finish stone;
        stone.color=max(.026,lerp(gray.xxx,dye,.384)*float3(.84,.934,1.015));
        stone.normal=unitOr(n+1.13*tangent,n);
        stone.occlusion=lerp(.25,1.,base.a);
        stone.roughness=clamp(micro.b*(1.-.57*wetness),.176,.87);
        stone.metal=0.;
        return stone;
    }
    if((hunter && k>=24 && k<=28)||(!hunter && ((k>=50 && k<=54)||k==63||item.animation.y==.25||item.animation.y==.375||item.animation.y==.5||item.animation.y==.625||item.animation.y>=13.))) {
        Finish tissue;
        tissue.normal=n;tissue.color=i.color;tissue.metal=0;
        tissue.occlusion=1.;tissue.roughness=.4;
        if(hunter && k==24 && i.uv.x>.003) {
            // The original UV island follows the eyelids and lip topography.
            float4 pigment=0,relief=0;
            float3 ridge=0;
            projectedLayer(i.uv,ddx(i.uv),ddy(i.uv),ddx(i.pos),ddy(i.pos),10.,1.,pigment,relief,ridge);
            float3 dye=toDisplay(pigment.rgb);
            float3 surface=lerp(i.color,dye*1.044,.85);
            tissue.color=max(.035,surface+(dye*1.044-i.color)*.36);
            tissue.normal=normalize(n+ridge*.54);
        }
        return tissue;
    }
    bool cloth=k==17 || k==40, leather=k==16||k==22||k==31||k==30;
    bool rock=k==4||k==15||k==29||k==35||k==36||k==37||k==60;
    bool plate=k==33||k==3||k==2||k==6||k==13||k==20||k==18;
    float3 a=abs(normalize(i.restNormal));
    bool horizontal=a.y>=max(a.x,a.z);
    bool floor=!hunter && k==0 && horizontal && (i.pos.y<.25 || abs(i.pos.y-3.60)<.03);
    bool wall=!hunter && k==0 && !floor;
    bool dockSteel=!hunter && (k==48||k==49);
    float slice=dockSteel?4:floor?1:wall?8:rock?2:plate?3:k==1?4:cloth?5:leather?6:k==5?7:0;
    float scale=floor?.337:wall?.384:rock?.193:plate?1.23:k==1?1.17:cloth?3.3:leather?2.55:k==5?.61:.405;
    if(dockSteel)scale=1.878;
    if(k==40)scale=1.92;
    if(k==4)scale=.421;
    if(k==29)scale=2.36;
    if(k==35||k==36||k==37)scale=.469;
    if(k==60)scale=1.118;
    if(k==30||k==31)scale=1.34;
    float3 q=i.rest;
    float2 uv=horizontal?q.xz:float2(a.x>a.z?q.z:q.x,-q.y);
    uv=uv*scale;
    // Object-space projection stays attached to rigid and deforming surfaces.
    // The derivatives recover a tangent frame for each projected face.
    float2 ux=ddx(uv),uy=ddy(uv);
    float3 px=ddx(i.pos),py=ddy(i.pos);
    float4 base=0,tex=0;
    float3 bump=0;
    float3 coord=i.rest*float3(1,-1,1)*scale;
    float3 dx=ddx(coord),dy=ddy(coord);
    if((cloth||leather||k==29||rock||k==1||dockSteel)&&depth<87.) {
        float3 weights=a*a;weights*=weights;
        weights/=max(.00001,dot(weights,1.));
        projectedLayer(coord.zy,dx.zy,dy.zy,px,py,slice,weights.x,base,tex,bump);
        projectedLayer(coord.xz,dx.xz,dy.xz,px,py,slice,weights.y,base,tex,bump);
        projectedLayer(coord.xy,dx.xy,dy.xy,px,py,slice,weights.z,base,tex,bump);
    } else {
        projectedLayer(uv,ux,uy,px,py,slice,1.,base,tex,bump);
    }
    // A second, rotated scale breaks the repeat on continuous concrete and rock.
    if((k==0 || rock) && depth<95.) {
        float phase=smoothstep(.23,.76,bandNoise(q.xz*.24+q.y*.29));
        float2x2 rot=float2x2(.473,-.56,.56,.473);
        float4 alt=albedoMap.SampleGrad(wrapSampler,float3(mul(rot,uv)+.412,slice),mul(rot,ux),mul(rot,uy));
        base=lerp(base,alt,.46*phase);
    }
    float3 perceptual=toDisplay(base.rgb);
    float lum=dot(float3(.23,.66,.11),perceptual);
    float avg=floor?.49:wall?.376:rock?.236:plate?.267:k==1?.52:cloth?.66:leather?.288:k==5?.302:.572;
    float gain=clamp((lum+.055)/(avg+.055),.34,1.86);
    Finish o;
    o.color=i.color*lerp(1.,gain,cloth?.88:leather?.56:plate?.57:.92);
    if(k==0||rock||k==1) o.color*=lerp(1.,perceptual/(lum+.015),k==1?.22:.36);
    o.occlusion=lerp(1.,base.a,leather?.38:.77);
    float strength=rock?1.1:plate?.82:k==1?.48:cloth?.85:leather?.46:.98;
    strength*=1.-.72*wetness;
    o.normal=normalize(n+strength*bump);
    o.roughness=clamp(tex.b*(1.-.55*wetness),.13,.94);
    o.metal=plate?tex.a*(k==3||k==20?.14:.84):k==1?.23:0;
    if(dockSteel) {
        float2 patina=q.xz+float2(.779,-.97)*q.y;
        deckMetal(i,n,perceptual,bump,grain4(patina*8.),
                  noise(patina*2.),wetness,depth,o);
    }
    return o;
}
#include "rooms.hlsli"
float mirrorPlane() {return item.animation.x>2.5?f.beacon.y:f.screen.w;}
float mirrorHeight(float y) {
    // Coplanar trims stand 12 mm above the concrete. Give both hardware
    // clipping and the fragment fallback a quarter millimetre of clearance
    // so the fittings do not intermittently reflect their own underside.
    return y-(mirrorPlane()+.01225);
}
float footShade(float3 p,float4 foot,float2 axis) {
    if(foot.w==0)return 1.;
    float3 d=p-foot.xyz;
    float h=abs(d.y);
    float2 off=float2(dot(d.xz,axis),dot(d.xz,float2(-axis.y,axis.x)));
    float2 radius=float2(foot.w,.162+foot.w*.26);
    float2 q=off/(radius+.74*h);
    float2 blur=off/(radius*1.91+h);
    float contact=.73*exp2(-dot(q,q)*1.54-30.*h);
    float ambient=.32*exp2(-dot(blur,blur)-7.2*h);
    return (1.-contact)*(1.-ambient);
}

float animalShade(float3 p) {
    float shade=1.;
    [unroll]for(int k=0;k<10;k+=5) {
        float4 root=f.paws[k+4];
        float2 d=p.xz-root.zw;
        [branch]if(f.paws[k].w>0. && dot(d,d)<4.84) {
            float2 q=float2(dot(d,root.xy),dot(d,float2(-root.y,root.x)));
            float h=abs(p.y-f.paws[k].y);
            float contact=1.-.349*exp2(-9.*q.x*q.x-1.86*q.y*q.y-2.17*h);
            [unroll]for(int j=0;j<4;++j)contact*=footShade(p,f.paws[k+j],root.xy);
            shade*=lerp(contact,1.,smoothstep(18.,25.,length(p-f.eyeTime.xyz)));
        }
    }
    return shade;
}

// A moving break in the overcast. Use the same projected cloud shadow
// on the ground and sprigs, with a much smaller key in heavy rain.
float cloudKey(float3 p) {
    float2 q=p.xz-p.y*f.sun.xz/max(.05,f.sun.y);
    float v=bandNoise(q*.021+f.eyeTime.w*float2(.0038,.0027));
    return (.16+.84*smoothstep(.33,.726,v))*(1.-.65*smoothstep(.68,1.5,f.sun.w));
}

// Broadleaf highlights break up along each vein. Read the same frond atlas
// as the alpha test so the wet line follows a leaf as the wind moves it.
float3 waxedLeaf(Surface i,float3 view,float3 base,float depth,float open) {
    float2 st=i.uv;
    float4 detail=reliefMap.Sample(wrapSampler,float3(st,i.kind==44?14:15));
    float3 normal=normalize(i.normal);
    if(dot(view,normal)<0)normal=-normal;
    float3 a=ddx(i.pos),b=ddy(i.pos);
    float2 s=ddx(st),t=ddy(st);
    float parity=s.x*t.y>s.y*t.x?1.:-1.;
    float3 u=unitOr(a*t.y-b*s.y,float3(1,0,0))*parity;
    float3 v=unitOr(b*s.x-a*t.x,float3(0,0,1))*parity;
    float2 bump=detail.rg*2.-1.;
    float3 m=normalize(normal+.82*(u*bump.x+v*bump.y));
    float3 reflected=reflect(-view,m);
    float pointing=saturate(abs(dot(view,m)));
    float rim=pow(1.-pointing,3.);
    float vein=.54+.46*smoothstep(.28,.74,detail.b);
    float gloss=.031+.23*rim;
    float bead=pow(saturate(dot(reflected,normalize(float3(.24,.90,.38)))),15.);
    float catchlight=gloss*smoothstep(-.17,.56,reflected.y)+.14*bead;
    float visibleRange=1.-smoothstep(11.,31.,depth);
    return base*(.83+.21*detail.b)+float3(.55,.73,.8)*vein*visibleRange*catchlight*(.63+.58*open);
}

// Only the wind-driven meshes test alpha. All rigid scenery can use
// early depth tests without holes in the canopy or the underlying rocks.
float3 greenery(Surface i, bool mirror) {
    float3 p=i.pos;
    float3 eye=f.eyeTime.xyz;
    if(mirror) eye.y=2*mirrorPlane()-eye.y;
    float3 view=normalize(eye-p);
    float depth=length(eye-p);
    // Keep the nearest needles from filling the lens as the camera
    // moves through a bough. Farther leaves still mask the hunter.
    if(!mirror&&f.field.w>.5&&depth<1.16) {
        float grain=frac(52.982*frac(dot(floor(i.h.xy),float2(.06711056,.00583715))));
        clip(smoothstep(.736,1.151,depth)-grain-.0001);
    }
    float breakthrough=f.field.w>.5?cloudKey(p):0.;
    float outer=f.field.w*smoothstep(39.,64.,length(p.xz));
    if(i.kind!=32) {
        float4 leaf=frond(i.uv,i.kind);
        float crowd=bandNoise(p.xz*1.62+p.y*.53);
        float3 reflectance=toDisplay(leaf.rgb)*float3(.744,.964,.808);
        float top=abs(dot(i.normal,f.sun.xyz));
        float open=visibility(p,normalize(i.normal)*sign(dot(i.normal,f.sun.xyz)));
        float3 green=lerp(reflectance,i.color,.27)*(.42+.45*crowd+.178*top+.11*open);
        green+=float3(.097,.105,.028)*pow(saturate(dot(f.sun.xyz,-view)),3)*open;
        green*=lerp(.42,1.,smoothstep(.006,.274,p.y));
        green*=1.+breakthrough*open*float3(.578,.459,.174)*(.58+.57*top);
        green+=float3(.104,.094,.032)*breakthrough*pow(saturate(dot(f.sun.xyz,-view)),2)*open;
        if(f.field.w>.5) {
            green=lerp(green,green*float3(.744,1.041,1.19),i.kind==44?.83:.33);
            green=waxedLeaf(i,view,green,depth,open);
            float wall=smoothstep(41.,55.,p.y)*(1.-smoothstep(12.,51.,abs(p.x+137.)));
            green*=lerp(float3(1.,1.,1.),float3(.69,.786,.842),wall);
            float transmission=saturate(dot(f.sun.xyz,-view));
            float scatter=pow(transmission,4.)*breakthrough*open;
            green*=lerp(float3(1.,1.,1.),float3(.887,.896,.842),outer);
            green+=outer*float3(.246,.145,.022)*scatter*(.317+1.15*top);
        }
        return fogAt(p,green,depth);
    } else {
        float4 sprig=needles(i.uv);
        float4 tex=reliefMap.Sample(wrapSampler,float3(i.uv,9));
        // Young tips catch the grey sky, the inner needles sit beneath
        // their neighbours. Share the mask with the sun and mirror passes.
        float tip=needleTip(i.uv);
        float light=.611+.238*tex.y+.172*tex.x;
        float3 dye=lerp(i.color,toDisplay(sprig.rgb)*float3(.71,.858,.806),.344);
        float3 foliage=dye*light*(.706+.577*tip);
        if(f.field.w>.5) {
            float mottling=noise(.044*p.xz+.053*p.y);
            foliage*=lerp(float3(.518,.685,.66),float3(1.07,1.11,.779),mottling);
            foliage+=float3(.061,.052,.016)*smoothstep(.49,.86,mottling)*tip;
            foliage*=lerp(float3(.86,.934,1.04),float3(1.04,1.04,1.056),sprig.a);
            if(i.uv.y>.5) {
                float flank=saturate(abs(i.uv.y-.75)*4.5);
                foliage*=.764+.27*flank+.19*tex.y;
            }
        }
        float thin=pow(saturate(dot(f.sun.xyz,-view)),4);
        float facing=abs(dot(f.sun.xyz,normalize(i.normal)));
        float horizon=visibility(p,float3(0,1,0));
        foliage*=.604+.236*horizon+.224*facing;
        foliage+=float3(.071,.102,.047)*thin*(.417+.77*tip);
        foliage+=float3(.045,.062,.072)*tip*tip*horizon*(.42+.58*facing);
        foliage*=1.+float3(.57,.454,.259)*breakthrough*(.19+.81*horizon)*(.53+.62*tip);
        foliage+=float3(.125,.11,.053)*thin*breakthrough*horizon;
        foliage+=float3(.233,.111,.013)*outer*thin*breakthrough*horizon*tip;
        float3 n=normalize(i.normal+.62*(tex.rgb-.5));
        float bead=smoothstep(.57,.92,abs(dot(n,normalize(f.sun.xyz+view))));
        foliage+=float3(.022,.048,.055)*tip*bead*(.55+.69*tex.b);
        return fogAt(p,foliage,depth);
    }
}

// Thin, two-sided grass takes light through the tip. Treating it like a
// wet solid washes out the green and leaves a row of bright square stalks.
float3 marshGrass(Surface i,float3 n,float3 view,float depth) {
    float t=saturate(i.uv.y);
    float3 p=i.pos;
    float brightness=smoothstep(0.,.91,t);
    float stem=1.-abs(i.uv.x*2.-1.);
    float sun=visibility(p,float3(0,1,0));
    float gap=cloudKey(p);
    float back=pow(saturate(dot(f.sun.xyz,-view)),3.);
    float3 tip=lerp(i.color*float3(.67,.79,.55),i.color,brightness);
    float3 grass=tip*(.33+.52*brightness+.20*sun+.173*stem);
    grass*=.75+.265*abs(dot(n,f.sun.xyz));
    grass+=float3(.091,.119,.038)*brightness*back*(.35+sun);
    grass+=float3(.053,.072,.079)*brightness*pow(1.-saturate(dot(n,view)),3.);
    grass*=1.+float3(.53,.442,.149)*sun*gap;
    return fogAt(p,grass,depth);
}

// Forest soil, washed aggregate and the darker saturated river margins.
// Blend scanned normal and reflectance maps before lighting. Tree cover is
// sampled from the same plant survey used by the stealth simulation.
#include "headwater.hlsli"
#include "rainwell.hlsli"
float3 forestFloor(Surface i,float3 n,float3 eye,float depth,bool mirror) {
    float3 p=i.pos;
    float2 s=p.xz;
    float3 dp=ddx(p),dq=ddy(p);
    float gorge=smoothstep(39.65,44.,p.y)*(1.-smoothstep(101.,137.,p.y))
                 *(1.-smoothstep(26.,50.,abs(p.z-73.)))*(1.-smoothstep(16.,38.,abs(p.x+135.)));
    float3 rockColor=0;
    [branch] if(gorge>.001) {
        float damp=1.-smoothstep(4.,22.,abs(p.z-72.));
        rockColor=gorgeStone(p,n,dp,dq,eye,depth,damp);
        if(gorge>=.9999)return fogAt(p,rockColor,depth);
    }
    float gate=smoothstep(.45,1.72,p.y);
    float clump=bandNoise(s*.43)+.236*(noise(s*4.56)-.5);
    float streak=bandNoise(s*float2(.079,.167));
    float bank=(i.uv.x-.5)*4.+.424*(clump-.5)+.35*(streak-.5);
    float gravel=i.uv.y*(1.-smoothstep(.176,.956,bank));
    gate*=1.-gravel;
    float steep=1.-smoothstep(.705,.942,n.y);
    float sand=saturate(max(steep,1.-gate)+smoothstep(.644,.87,clump)*.61);
    float leaf=(1.-sand)*smoothstep(.28,.634,.74*clump+.26*streak);
    float4 dye=0,grain=0;
    float3 bump=0;
    float2 a=.364*s+float2(.11,-.21)*streak;
    float2 b=.206*float2(s.x-.713*s.y,s.y+.713*s.x);
    float2 c=.483*float2(s.y+.346*s.x,s.x-.346*s.y);
    projectedLayer(a,ddx(a),ddy(a),dp,dq,16.,sand,dye,grain,bump);
    projectedLayer(b,ddx(b),ddy(b),dp,dq,17.,leaf,dye,grain,bump);
    projectedLayer(c,ddx(c),ddy(c),dp,dq,18.,1.-leaf-sand,dye,grain,bump);
    float3 diffuse=toDisplay(dye.rgb);
    float luma=dot(diffuse,float3(.21,.68,.11));
    diffuse=lerp(luma.xxx,diffuse,.53+.21*leaf)*lerp(float3(.664,.775,.794),float3(.85,.996,.821),gate);
    float moss=smoothstep(.614,.82,clump)*smoothstep(.28,.91,streak)*gate;
    diffuse*=lerp(float3(1,1,1),float3(.69,1.24,.664),moss);
    diffuse*=lerp(float3(1.,1.,1.),float3(1.48,1.11,.916),gravel);
    // Mixed mud, gravel and the fractured rock of eroded banks. Sample
    // the rock at pebble scale, leaving seams of fines between the bars.
    float outer=smoothstep(39.,58.,max(abs(p.x),abs(p.z)));
    float wrack=max(gravel,outer*(1.-smoothstep(.37,1.37,p.y-f.screen.z+.46*(clump-.5))));
    float scour=smoothstep(.226,.681,.595*clump+.405*streak+.117*noise(s*6.79))*wrack;
    float2 chip=float2(.881*s.x+.553*s.y,.881*s.y-.553*s.x);
    float4 cobble=0,relief=0;float3 facets=0;
    projectedLayer(chip,ddx(chip),ddy(chip),dp,dq,13.,scour,cobble,relief,facets);
    if(scour>.004) {
        float4 part=cobble/scour;
        float3 rock=toDisplay(part.rgb);
        float grit=dot(rock,float3(.237,.674,.089));
        float crust=smoothstep(.155,.591,grit);
        float coverage=scour*(.47+.473*crust);
        diffuse=lerp(diffuse,(.356*rock+.68*grit)*float3(.832,.908,.903)*(.697+.639*crust),coverage);
        dye.a=lerp(dye.a,part.a,coverage);
        bump=bump*(1.-coverage)+facets*.874;
    }
    granite(p,n,depth,dp,dq,diffuse,bump,dye.a);
    float damp=1.-smoothstep(-.22,1.67,p.y-f.screen.z+.4*(clump-.5));
    damp=max(damp,i.uv.y*(1.-smoothstep(.039,.82,bank)));
    float shade=.662+.338*i.openness;
    float wet=saturate(.31+.33*damp+.26*streak+.29*(grain.b-.57));
    float sheen=wrack*smoothstep(.53,.97,wet+.24*(clump-.5));
    float3 N=normalize(n+bump*(.91-.38*wet+.496*wrack));
    float3 view=normalize(eye-p);
    float direct=visibility(p,n)*saturate(dot(N,f.sun.xyz));
    float ao=lerp(.45,1.,dye.a);
    float3 albedo=toLinear(diffuse)*ao*shade*(.825+.36*streak-.342*wet);
    albedo*=1.-.268*sheen;
    float3 linearColor=albedo*(float3(.39,.549,.654)*(.463+.575*saturate(N.y))+
                               float3(.942,.913,.794)*direct*.677);
    float gap=cloudKey(p);
    float pockets=lerp(.36,1.44,smoothstep(.18,.79,clump+.42*(streak-.4)));
    float washed=smoothstep(.12,.89,wrack);
    float flakes=smoothstep(.07,.36,dot(diffuse,float3(.297,.583,.12)));
    albedo*=lerp(float3(1.,1.,1.),float3(1.65,1.08,.631),washed*flakes);
    linearColor+=albedo*(float3(1.32,1.08,.533)*gap*direct*pockets+float3(.078,.086,.091));
    linearColor+=campLight(p,N,albedo);
    float3 outRay=reflect(-view,N);
    float cloud=smoothstep(-.02,.61,outRay.y);
    float rim=pow(saturate(1.-dot(N,view)),4.);
    float gloss=(.029+.25*rim)*wet*(.22+.78*wet);
    linearColor+=float3(.467,.601,.653)*cloud*gloss*shade*ao*(1.+.973*sheen);
    linearColor+=float3(.793,.716,.529)*.541*sheen*ao*pow(saturate(dot(f.sun.xyz,outRay)),86.)*direct;
    float contact=coverShade(p,f.coverA)*coverShade(p,f.coverB)*animalShade(p);
    if(f.contact.w>0.)contact*=footShade(p,f.soles[0],f.footAxis.xy)*footShade(p,f.soles[1],f.footAxis.xy);
    if(f.localPosition.w>0.)contact*=footShade(p,f.soles[2],f.footAxis.zw)*footShade(p,f.soles[3],f.footAxis.zw);
    linearColor+=float3(.260,.217,.131)*gloss*pow(saturate(dot(f.sun.xyz,outRay)),9.)*gap*direct;
    return fogAt(p,lerp(toDisplay(linearColor*contact),rockColor,gorge),depth);
}

// Specialise at compile time. Scenery and floating equipment never need
// skin, lashes, muscle response or the hunters' contact effects.
float3 illuminate(Surface i, bool mirror, bool hunter, bool dissolves=false) {
    float3 p=i.pos;
    float3 eye=f.eyeTime.xyz;
    if(mirror) eye.y=2*mirrorPlane()-eye.y;
    float3 view=normalize(eye-p);
    float depth=length(eye-p);
    float3 n=normalize(i.normal);
    n*=dot(n,view)<0?-1.:1.;
    if(!hunter && i.kind==64)return forestFloor(i,n,eye,depth,mirror);
    if(!hunter && i.kind==12)return marshGrass(i,n,view,depth);
    if(!hunter && !mirror && i.kind==61) {
        // The collecting pool and the landing share an elevation. Reuse
        // the upper reflection tile, perturbing it with falling run-off.
        float2 q=p.xz-poolCenter;
        float2 ellipse=q*float2(1.,1.163);
        float theta=atan2(ellipse.y,ellipse.x);
        float lip=1.422+.076*sin(3.*theta)+.029*sin(7.*theta);
        float range=length(ellipse);
        float distance=abs(range-lip);
        float time=f.eyeTime.w;
        float splash=1.-smoothstep(.024,.246,distance);
        float3 rings=0.;
        float pixel=max(length(ddx(q)),length(ddy(q)));
        [branch]if(distance<.618&&depth<19.) {
            int sector=int(floor(frac(theta*.15915494)*outlets));
            [unroll]for(int j=-6;j<=6;++j) {
                RunoffDrop drop=roofDrain(sector+j,time);
                float2 radius=p.xz-drop.foot;
                float r=length(radius);
                float front=r-.587*drop.age;
                float motion=sin(front*117.)*exp(-37.*abs(front));
                float amplitude=drop.amount*(1.-smoothstep(.033,.765,drop.age));
                float guard=1.-smoothstep(.38,.469,r);
                rings+=float3(radius*(motion/max(.005,r)),exp(-47.*r-36.*drop.age)+.083*abs(motion))*amplitude*guard;
            }
            rings*=1.-smoothstep(.014,.049,pixel);
        }
        float4 surface=grain4(p.xz*float2(3.61,4.76)+time*float2(.139,.19));
        float4 wave=grain4(p.xz*float2(8.74,12.31)+time*float2(.32,-.27)+.247*surface.rg);
        float4 high=grain4(p.xz*29.2-time*.74+.424*wave.bg);
        float2 outward=ellipse/max(.001,range);
        float2 slope=.023*(surface.rb-.5)+.022*(wave.zy-.5)+.012*(high.rg-.5);
        float2 spill=sign(range-lip)*outward*sin(distance*39.-time*9.3+.926*wave.r)/(1.+5.2*distance);
        slope+=.019*spill+.122*rings.xy*f.sun.w+.03*(high.bg-.5)*splash;
        float3 N=normalize(float3(slope.x,1.,slope.y));
        float3 ray=reflect(-view,N);
        float4 target=mul(f.viewProj,float4(p+ray*float3(1.,-1.,1.)*4.82,1.));
        float2 uv=.5+.5*target.xy/max(.001,target.w);
        float3 mirror=mirrored(uv,true);
        float3 vault=mirrored(i.h.xy/f.screen.xy,true);
        mirror=lerp(mirror,vault,.079);
        float3 bed=float3(.008,.026,.028)*(.61+.83*surface.a);
        float opening=1.-smoothstep(.339,2.917,range);
        float footprint=smoothstep(.013,.272,abs(ray.y));
        float3 body=bed+float3(.042,.073,.085)*opening*(.67+.33*footprint);
        float fresnel=.039+.91*pow(saturate(1.-abs(dot(view,N))),4.7);
        float3 glow=body+mirror*(.253+.781*fresnel);
        float bead=pow(saturate(.523*wave.g+.686*high.a-.196),5.)*splash;
        glow+=float3(.65,.841,.894)*(.79*rings.z+.39*bead)*f.sun.w;
        return fogAt(p,toDisplay(glow),depth);
    }
    if(hunter && (i.kind==55||i.kind==56)) {
        if(dissolves && item.animation.z>1.5)discard;
        // Wet edge beads have a convex sky reflection above a refracted
        // image of the darker surface. Fresnel brightens their silhouette.
        float facing=saturate(dot(n,view));
        float3 ray=reflect(-view,n);
        float3 sky=radiance(ray);
        float3 glint=lerp(float3(.048,.067,.081),sky,smoothstep(-.108,.37,ray.y));
        float3 transmitted=toLinear(i.color)*(.24+.31*saturate(n.y));
        float caustic=pow(saturate(dot(n,normalize(view-float3(.13,.85,.07)))),36.);
        float sparkle=pow(saturate(dot(ray,normalize(float3(.14,.89,.38)))),22.);
        float3 bead=lerp(transmitted,glint,.062+.89*pow(1.-facing,4.));
        bead+=float3(.82,.897,.94)*(.55*caustic+1.34*sparkle);
        return fogAt(p,toDisplay(bead),depth);
    }
    float up=saturate(n.y);
    float2 plane=abs(n.y)>.66?i.rest.xz:float2(abs(n.x)>.68?i.rest.z:i.rest.x,i.rest.y);
    if(hunter)
        plane=i.rest.xy+float2(.71,-.26)*i.rest.z;
    float2 key=plane+float2(i.rest.x+i.rest.z,i.rest.y)*.17;
    float4 fine=grain4(key*48.);
    float4 flake=grain4(key*8.);
    float4 rock=grain4(key*.61);
    float patch=bandNoise(key*1.09);
    float large=bandNoise(float2(plane.x*6.8,plane.y*.48)+i.rest.xz*.08);
    float dark=indoor(p);
    float shadow=visibility(p,n);
    float ripple=0;
    if(!hunter && up>.92 && (p.y<.05||abs(p.y-f.beacon.y)<.021) && i.kind==0) {
        float wet=bandNoise(p.xz*.69+.35*rock.xy)+.092*flake.y+.032*fine.x;
        ripple=.19+.81*smoothstep(.475,.677,wet);
    }
    float rain=(1.-dark)*(.18+.48*up);
    float soaked=max(max(rain,ripple),1.-smoothstep(.02,.56,p.y-f.screen.z+.13*patch));
    Finish mat=scanned(i,n,soaked,depth,hunter);
    float3 c=mat.color;
    float emissive=0,surfaceAO=1;
    float rough=mat.roughness;
    if(!hunter&&item.animation.y==.25) {
        ratchetFinish(i,n,soaked,depth,mat,c,rough,emissive);
    } else if(!hunter&&item.animation.y==.375) {
        pantherFinish(i,n,soaked,depth,mat,c,rough,emissive);
    } else if(!hunter&&item.animation.y==.5&&i.kind==17) {
        // Guard hair runs down the flank but fans out from the short,
        // lighter muzzle. All three fields follow the rest-space sculpt.
        float3 q=i.rest;
        float crown=smoothstep(.36,1.14,q.y);
        float muzzle=1.-smoothstep(-1.19,-.94,q.z);
        float brow=exp(-156.*dot(q.xy-float2(0.,.996),q.xy-float2(0.,.996)));
        float4 clump=grainAt(q*float3(24.,29.,18.));
        float4 wave=grainAt(q*float3(64.,41.,49.));
        float2 warp=1.89*clump.rg+.61*wave.ba;
        float2 st=float2(q.x+q.y*.42+q.z*(1.-.82*crown),q.z-.51*q.y);
        float2 side=float2(q.z+q.y*(.33+.68*crown),q.y-q.z*.32);
        float4 b=grain4(st*float2(620.,98.)+warp);
        float4 h=grain4(side*float2(691.,83.)+warp);
        float4 locks=lerp(b,h,smoothstep(.25,.78,abs(i.restNormal.x)));
        float2 face=float2(abs(q.x),q.y-.848);
        float radial=max(.011,length(face));
        float polar=atan2(face.y,max(.0001,face.x));
        float2 nap=float2(polar*(62.+43.*radial)+q.z*19.+10.*face.x,
                          radial*127.+q.z*43.);
        float4 down=grain4(nap+warp*2.32);
        float4 strand=grain4(1.85*nap+warp*3.84+4.7*down.rg);
        float4 tuft=lerp(locks,.54*down+.46*strand,muzzle);
        float contrast=1.-smoothstep(4.,14.,depth);
        float guard=lerp(.49,tuft.x,contrast);
        float variation=.36+.46*clump.r+.33*wave.b+.56*guard;
        float3 under=lerp(float3(.142,.113,.099),float3(.412,.301,.21),saturate(.135+.695*crown));
        float bridge=exp(-226.*q.x*q.x)*smoothstep(.86,1.,q.y);
        float socket=exp(-1310.*pow(abs(q.x)-.091,2.)-2380.*pow(q.y-.986,2.));
        float chest=1.-smoothstep(-1.162,-.976,q.z);
        float bib=.82+.18*smoothstep(.64,.86,q.y);
        under=lerp(under,float3(.448,.33,.229)*bib,chest);
        c=lerp(i.color,under,.47)*variation*(1.+.43*muzzle-.16*brow-.131*bridge*muzzle-.42*socket*muzzle);
        float3 grain=.29*(clump.brg-.5)+.33*(wave.bgr-.5)+(.75+.25*muzzle)*contrast*(tuft.grb-.5);
        mat.normal=normalize(n+grain-n*dot(grain,n));
        mat.occlusion=clamp(.88+.19*clump.b-.112*(1.-crown),.42,1.);
        mat.metal=0;rough=.65+.23*tuft.g-.115*soaked;
    } else if(!hunter&&item.animation.y==.5&&i.kind==22) {
        float4 pores=grainAt(i.rest*636.);
        c=i.color*(.84+.33*pores.g);
        mat.normal=normalize(n+.112*(pores.bgr-.5));
        mat.occlusion=.965;mat.metal=0;
        rough=.42+.17*pores.b-.121*soaked;
    } else if(!hunter&&item.animation.y==.625&&(i.kind==29||i.kind==30||i.kind==31)) {
        // The mantle is grown in thin ridges. Mineral deposits dull the
        // weather-facing surface but leave a blue-green return on each lip.
        float3 q=i.rest;
        float4 pore=grainAt(q*float3(157.,182.,237.));
        float4 shell=grainAt(q*float3(8.6,7.1,4.7));
        float tide=q.z*59.4+q.y*25.8+q.x*4.2+4.23*shell.a+1.36*pore.r;
        float ridge=.5+.5*cos(tide);
        float scuff=smoothstep(.61,.87,shell.g*.61+pore.g*.39);
        float3 fleck=.247*(pore.rgb-.5)+.153*(shell.bgr-.5);
        float3 orient=normalize(n+fleck-n*dot(n,fleck));
        float viewCos=saturate(abs(dot(orient,view)));
        float pearl=.48+.46*sin(5.3*viewCos+4.12*shell.y);
        float damp=saturate(.065+.91*up+.3*scuff);
        c=i.color*(.574+.297*pore.r+.281*shell.b+.178*ridge);
        mat.normal=orient;
        mat.occlusion=.86+.136*pore.g;
        mat.metal=.21-.173*scuff;
        rough=.629-.355*damp+.181*scuff;
        if(i.kind==29) {
            float3 hue=lerp(float3(.102,.033,.148),float3(.021,.172,.196),pearl);
            c+=hue*ridge*(.17+.63*up+.29*(1.-viewCos));
            c=lerp(c,float3(.537,.498,.408),scuff*.481);
        } else if(i.kind==30) {
            c+=float3(.048,.157,.126)*pearl*(1.-viewCos);
            rough=.254+.227*scuff-.088*damp;
        } else {
            float ribs=pow(saturate(.51+.49*cos(14.7*q.x+5.87*q.y+shell.r*.94)),3.);
            c*=.92+.277*shell.r+.134*ribs;
            emissive=.077+.233*shell.a+.068*ridge+.09*ribs;
            rough=.285;
        }
    } else if(!hunter&&item.animation.y==.875&&i.kind==19) {
        // Broken end grain runs across a log. The wet fibres on the
        // outside follow its axis and turn with each world instance.
        float3 q=i.rest;
        float2 st=float2(q.z*.77+q.y,q.x);
        float4 bark=grain4(st*float2(203.,16.));
        float4 grain=grain4(st*float2(422.,42.)+bark.bg*2.18);
        float4 ring=grain4(q.yz*369.21+.51*grain.gr);
        float4 layer=lerp(grain,ring,smoothstep(.52,.91,abs(i.restNormal.x)));
        float dark=1.-smoothstep(.018,.138,q.y);
        float crack=smoothstep(.64,.93,bark.y);
        c=i.color*(.52+.56*layer.r+.475*bark.b+.129*layer.a)*(.98-.43*dark-.26*crack);
        mat.normal=normalize(n+.295*(layer.brg-.5)+.205*(bark.gbr-.5));
        mat.occlusion=.951-.247*dark;
        rough=.591+.233*layer.b-.204*soaked;mat.metal=0;
    } else if(!hunter&&item.animation.y==.75&&i.kind==5) {
        float3 wood=i.rest;
        float2 st=abs(wood.x)>.96?wood.xz+wood.y*float2(.062,.26):wood.yz+wood.x*float2(.046,.193);
        float4 wet=grain4(st*float2(223.,47.));
        float4 fiber=grain4(st*float2(531.,79.)+wet.ga*1.52);
        c=i.color*(.59+.71*fiber.r+.25*wet.b);
        mat.normal=normalize(n+.187*(fiber.bgr-.5)+.126*(wet.rgb-.5));
        rough=.57+.28*wet.g-.28*soaked;
    } else if(!hunter && item.animation.y>=13.) {
        // Shell layers follow each piece through the entire wrist arc.
        // The seams are sculpted. Scuff the exposed edges and deepen
        // the pores between the ridges at the scale of a close hand.
        float3 q=i.rest;
        float4 pores=grainAt(q*float3(319.,416.,257.));
        float4 tide=grainAt(q*float3(53.,86.,22.));
        float phase=q.z*127.+q.y*331.+42.*q.x+.52*sin(69.*q.z);
        float rings=.5+.5*sin(phase+2.4*tide.g+1.17*pores.r);
        float lines=smoothstep(.716,.979,rings);
        float chipped=smoothstep(.598,.831,.62*tide.y+.38*pores.b);
        float high=pow(saturate(i.openness),3.);
        float speckle=smoothstep(.717,.89,pores.y);
        float rim=1.-saturate(dot(n,view));
        float3 fleck=pores.rgb-.5;
        float fineScale=.22*(1.-smoothstep(.437,1.89,depth));
        mat.normal=normalize(n+fineScale*(fleck-n*dot(n,fleck)));
        c=i.color*(.693+.417*pores.w+.281*tide.z);
        if(i.kind==31) {
            // Golden resin above a darker, irregular vein.
            float eye=.5+.5*sin(q.z*54.+q.x*67.+3.71*dot(n,view));
            c=i.color*lerp(.454,1.27,.484*tide.g+.3*eye+.216*rings);
            c+=float3(.12,.072,.037)*lines;
            mat.normal=normalize(n+.031*fleck);
            rough=.117+.071*pores.w+.096*chipped;
            mat.metal=.19;
        } else if(i.kind==28) {
            float band=1.-smoothstep(.012,.079,abs(q.z+.32*item.animation.w));
            emissive=.193+.29*item.animation.z+.405*item.animation.w+.113*band;
            rough=.129;
        } else if(i.kind==22) {
            float thread=.5+.5*sin(1588.*q.z+737.*q.x+3.24*tide.y);
            c*=.609+.352*thread+.192*tide.w;
            rough=.57+.16*pores.r;
        } else if(i.kind==2) {
            c=lerp(c,float3(.194,.296,.272),chipped*(1.-.78*high));
            mat.metal=.83-.42*chipped;
            rough=.199+.193*tide.g+.116*chipped;
        } else {
            float shell=i.kind==29?1.:0.;
            float3 nacre=lerp(float3(.427,.359,.285),float3(.085,.129,.146),shell);
            c=lerp(c,nacre,saturate(chipped*.81+.081*lines+.136*speckle));
            c+=high*(.046+.095*rim+.119*speckle)*float3(1.,.92,.796);
            c*=.883+.113*rings+.08*tide.b;
            mat.metal=.17+.107*high;
            rough=.204+.136*tide.w+.091*pores.z+.172*chipped;
        }
    } else if(!hunter && i.kind==0) {
        saltConcrete(i,n,plane,fine,flake,patch,large,depth,soaked,mat);
        c=mat.color;rough=mat.roughness;
    } else if(!hunter && (i.kind==54||i.kind==48||i.kind==49)) {
        marineCoating(i,n,plane,patch,large,fine,flake,soaked,mat);
        c=mat.color;rough=mat.roughness;
    } else if(!hunter && i.kind==50) {
        // Calcite on the rim catches more sky than the eroded cone wall.
        float rim=step(.77,i.color.r);
        float4 grit=grainAt(i.rest*244.);
        c=i.color*(.63+grit.r*.41+flake.b*.23);
        c=lerp(c,c*float3(.52,.61,.39),smoothstep(.56,.81,.64*flake.g+.36*fine.r)*(.83-.61*rim));
        rough=.27+.42*grit.g;
        mat.occlusion=.73+.22*rim;
        mat.normal=normalize(n+.46*(grit.rgb-.5));
    } else if(!hunter && i.kind>=51 && i.kind<=53) {
        shoreFinish(i,n,soaked,mat);
        c=mat.color;rough=mat.roughness;
    } else if(!hunter && i.kind==47) {
        c=bulkheadGlow(p,n,view,fine);
        rough=.169;emissive=.92;
    } else if(i.kind==1||i.kind==2||i.kind==6||i.kind==13||i.kind==18||i.kind==20||i.kind==3){
        float rust=smoothstep(.55,.758,large*.46+flake.g*.32+fine.b*.22);
        if(i.kind==1) {
            float salt=bandNoise(float2(p.x*5.17+p.z*3.83,p.y*7.66)+.17*flake.xy);
            float pits=smoothstep(.58,.79,salt*.41+fine.a*.33+flake.y*.26);
            float coat=smoothstep(.22,.71,salt*.37+large*.21+patch*.42);
            c=lerp(i.color*.87,c,.19+.58*coat);
            float abrasion=max(pits,smoothstep(.58,.81,up*.31+fine.a*.25+flake.x*.44));
            c=lerp(c,float3(.226,.109,.061),.76*rust);
            c=lerp(c,float3(.58,.557,.482)*(.53+.54*flake.r),abrasion);
            mat.metal=lerp(.14,.81,abrasion);
            rough=.32+.35*rust-.17*abrasion;
            mat.normal=normalize(mat.normal+.169*(fine.rgb-.5)*pits);
        } else c=lerp(c,float3(.42,.211,.126),rust*.4);
        if(i.kind==13){
            float2 grid=abs(frac(plane*float2(19.,8.4))-.5);
            c*=.43+.58*smoothstep(.26,.45,max(grid.x,grid.y));
        }
        if(i.kind==18)c*=lerp(.24,1.,step(.5,frac((p.y+p.x*.4+p.z*.5)*3.6)));
    } else if(!hunter && (i.kind==4 || i.kind==15 || i.kind==42 || i.kind==43)) {
        float tm=bandNoise(p.xz*.09+p.y*.14+flake.xy*.025);
        float bands=bandNoise(float2(plane.x*.51,plane.y*2.83+.21*plane.x+tm*2.));
        float cut=bandNoise(i.rest.xz*float2(.24,.38)+float2(i.rest.y*.47,-.12*i.rest.y));
        float grit=abs(2*grain4(plane*2.27).z-1);
        c*=(.24+tm*.71+.35*bands)*(.68+.64*cut+.15*grit);
        mat.normal=normalize(mat.normal+(.135+.17*cut)*(flake.rgb-.5));
        // A second triplanar sample traces steep striations across whole
        // shelves. Keep green growth on exposed ledges above the tide.
        float moss=smoothstep(.42,.91,up*.39+.36*cut+.25*patch+.16*tm)
                   *smoothstep(-.07,.76,p.y-f.screen.z+.23*cut);
        if(depth<98. && (i.kind==4 || i.kind>=42)) {
            float3 coord=float3(p.x,-p.y,p.z)*float3(.349,.228,.353);
            coord.x+=coord.y*.213;
            float3 weights=n*n;weights*=weights;
            weights/=max(1.e-4,dot(weights,1.));
            float4 surface=0,grain=0;
            float3 ridge=0,px=ddx(p),py=ddy(p),dx=ddx(coord),dy=ddy(coord);
            projectedLayer(coord.zy,dx.zy,dy.zy,px,py,11.,weights.x,surface,grain,ridge);
            projectedLayer(coord.xz,dx.xz,dy.xz,px,py,11.,weights.y,surface,grain,ridge);
            projectedLayer(coord.xy,dx.xy,dy.xy,px,py,11.,weights.z,surface,grain,ridge);
            float3 hue=toDisplay(surface.rgb);
            float valley=smoothstep(.28,.57,dot(hue,float3(.29,.59,.12)));
            float ridgeMix=(1.-smoothstep(71.,98.,depth))*(i.kind==4?.62:.27+.29*moss);
            c*=lerp(1.,.629+.982*valley,ridgeMix);
            if(i.kind==43&&item.animation.y<0.) {
                float fleck=grainAt(p*float3(4.67,9.75,3.82)+cut*1.02).r;
                float leaf=smoothstep(.297,.82,.32*tm+.47*cut+.21*fleck+.24*up);
                float cool=smoothstep(.35,.63,tm+.16*(fleck-.5));
                c*=lerp(float3(1.24,1.19,1.06),float3(.78,.939,1.01),cool);
                c=lerp(c,c*float3(.714,.924,.39)+.054*hue,.57*leaf);
            }
            mat.normal=unitOr(mat.normal+1.03*ridgeMix*ridge,mat.normal);
            mat.occlusion*=1.-ridgeMix*(1.-surface.a);
            moss*=.25+.75*smoothstep(.3,.49,hue.g);
            rough=lerp(rough,grain.z*.78,ridgeMix*.68);
        }
        float wild=f.field.w*smoothstep(39.,64.,length(p.xz));
        float turf=wild*smoothstep(.31,.78,moss+.37*(bands-.42));
        c=lerp(c,c*float3(.93,1.105,.72),moss);
        c=lerp(c,lerp(float3(.094,.127,.053),float3(.425,.498,.168),saturate(.598*bands+.514*cut))*(.657+.546*grit),turf*.64);
        rough=lerp(rough,.284+.395*turf,.681*wild);
        // The mineral tide line stays fixed on the stone. Only the fresh
        // wetting front travels up the exposed rock as the water rises.
        bool brook=i.kind==43 && i.color.z<0.;
        float waterMark=smoothstep(-.09,1.11,p.y-f.screen.z+cut*.36);
        if(brook) {
            float ledge=i.color.y;
            float level=i.color.x+.086*(tm-.57)+.113*(grit-.46);
            waterMark=smoothstep(.027,.477,level);
            float seams=grain4(float2(p.x*.28+p.z*.13,4.17*p.y-.891*p.z+tm*2.4)).b;
            float gritLine=smoothstep(.527,.861,.43*bands+.57*seams);
            float3 basalt=lerp(float3(.258,.279,.283),float3(.158,.172,.178),ledge);
            float3 wetStone=c*(.93+.282*gritLine)+basalt*(.217+.314*tm+.223*gritLine);
            float coverMoss=smoothstep(.374,.759,cut*.49+tm*.31+bands*.24+up*.18);
            float growth=coverMoss*smoothstep(.015,.37,level)*(.963-.783*ledge)*smoothstep(.04,.72,up);
            c=lerp(wetStone,float3(.204,.263,.097)*(.49+tm+.56*grit),growth);
        }
        c*=.664+.336*waterMark;
        rough=lerp(.177,rough,waterMark);
        [branch] if(depth<28. && i.kind!=15) {
            float detail=1.-smoothstep(13.,28.,depth);
            float4 mineral=grainAt(p*float3(24.,43.,24.)+1.21*flake.rbg);
            float4 chips=grainAt(p*float3(112.,142.,109.)+.63*mineral.xzy);
            float vein=abs(mineral.g+.39*mineral.x+.19*chips.b-.738);
            float salt=smoothstep(.43,.77,.52*mineral.g+.31*flake.z+.17*chips.y);
            float tideHeight=p.y-.724+.226*(cut-.5)+.159*(mineral.x-.5);
            float patina=1.-smoothstep(-.166,.073,tideHeight);
            float edge=(1.-smoothstep(.016,.096,abs(tideHeight)))*salt;
            float chip=1.-smoothstep(.01,.077,vein);
            float cover=saturate(.48*moss+.51*up+.43*patch+.274*mineral.z);
            float growth=smoothstep(.726,.987,cover)*(1.-patina);
            float3 basalt=lerp(float3(.119,.122,.121),float3(.279,.283,.268),.66*mineral.z+.34*chips.x);
            float3 stone=lerp(c,basalt,.27+.12*up);
            stone*=1.012+.57*(mineral.r-.5)+.37*(chips.w-.5);
            stone=lerp(stone,float3(.243,.297,.161)*(.56+.68*mineral.y),growth*.46);
            stone*=lerp(1.,float3(.764,.909,.856),patina*.89);
            stone+=float3(.138,.106,.079)*edge+float3(.074,.066,.051)*chip*salt*(1.-growth);
            c=lerp(c,stone,detail);
            float pores=dot(chips.gba-.5,float3(.39,.28,.33));
            rough=lerp(rough,clamp(.184+.253*growth+.29*salt+.19*pores-.077*patina,.134,.62),detail);
            float3 facets=(mineral.xyz-.5)*.32+(chips.yzw-.5)*.19;
            mat.normal=unitOr(mat.normal+detail*facets,n);
        }
        float snow=smoothstep(50,71,p.y+21*(tm-.5))*smoothstep(.49,.89,n.y+tm*.22);
        c=lerp(c,float3(.695,.754,.78),snow);
    } else if(!hunter && i.kind==5 && item.animation.y<0.) {
        // Wet cambium under the firs. Use height above each tree's own
        // footing, so the lichen line follows the bank rather than sea level.
        float foot=1.-smoothstep(.14,1.83,i.uv.y+.24*(large-.5));
        float crown=saturate(.37+.52*up+.45*foot);
        float2 st=float2(p.x+.592*p.z,p.y+.1*p.z);
        float stria=bandNoise(st*float2(7.2,.77)+.19*flake.rg);
        float lichen=bandNoise(p.xz*3.8+p.y*.83+.33*flake.rg);
        float spores=.53*lichen+.24*flake.y+.23*fine.g;
        float growth=.37*foot+.23*up+.27*patch+.26*spores;
        float moss=smoothstep(.567,.772,growth+.079*large);
        float gray=smoothstep(.693,.812,spores+.153*foot)*(.27+.43*crown);
        float rut=smoothstep(.47,.88,.57*stria+.32*large+.24*flake.r);
        c*=float3(.921,.954,.963)*(.691+.73*stria+.21*flake.g-.30*rut);
        c=lerp(c,float3(.405,.452,.38)*(.353+.95*spores),gray);
        float3 nap=lerp(float3(.078,.139,.081),float3(.418,.465,.166),saturate(.77*spores+.39*lichen-.14));
        c=lerp(c,nap*(.58+.85*fine.b+.142*stria),.857*moss);
        c*=.67+.33*smoothstep(-.058,.26,i.uv.y);
        mat.normal=normalize(mat.normal+(.18+.42*moss)*(fine.rbg-.5)+.122*(flake.brg-.5));
        rough=lerp(.296+.29*flake.r,.83,moss);
        soaked=max(soaked,.329+.29*foot);
        surfaceAO*=.826+.174*smoothstep(.0,.392,i.uv.y);
    } else if(!hunter && (i.kind==5 || i.kind==9)) {
        c*=(.69+.61*flake.r)*(.74+.41*patch);
        rough=.75;
    } else if(!hunter && i.kind==57 && item.animation.y==4) {
        // The shelter fans have an age gradient across each overlapping
        // plate. The ribs use their own mineral colour and grain instead.
        bool panel=i.color.b>i.color.r;
        float2 chart=i.uv;
        float4 pore=grainAt(i.rest*196.);
        float lightEdge=saturate((i.color.r-.28)*1.87);
        float stripe=chart.x*8.+.481*chart.y+.063*flake.r;
        float comb=.5+.5*cos(stripe*6.283);
        float rain=grain4(i.rest.xy*float2(181.,27.)+.53*flake.rb).x;
        float stain=.41*flake.g+.33*rain+.26*pore.b;
        float salt=smoothstep(.63,.87,stain);
        if(panel) {
            float thin=1.-smoothstep(.02,.238,chart.y+.05*flake.r-.048*rain);
            float oxidized=smoothstep(.532,.948,chart.y);
            float3 warm=lerp(float3(.424,.184,.131),float3(.814,.542,.316),stain);
            float3 deep=float3(.047,.118,.119);
            c=lerp(i.color,deep,.26+.46*oxidized);
            c+=float3(.161,.138,.095)*comb*comb*(.486+.51*stain);
            c=lerp(c,warm,thin*.826);
            c*=.468+.88*stain+.25*rain;
            float notch=.045*(pore.r-.5)+.013*sin(143.*chart.x)+.031*rain;
            float rim=1.-smoothstep(.031,.087,chart.y-notch);
            c=lerp(c,float3(.68,.601,.481)*(.406+.87*stain+.184*rain),rim*.924);
            c+=salt*float3(.114,.137,.111);
            rough=.117+.227*rain+.084*oxidized;
        } else {
            c=i.color*(.479+.698*stain+.105*rain+.163*salt);
            rough=.372+.124*pore.a-.183*lightEdge;
        }
        float pit=1.-smoothstep(.081,.143,pore.x+.188*flake.z);
        c*=1.-.536*pit;
        mat.normal=normalize(n+.242*(pore.xyz-.5)+.111*(flake.yzw-.5));
    } else if(!hunter && i.kind==57) {
        // Leaf ribs grow from the hinge along the curved shell.
        float2 grainUV=i.rest.xy*float2(376.,47.);
        float4 edge=grain4(grainUV+.391*flake.rg);
        float4 pore=grainAt(i.rest*531.);
        float rib=.5+.5*sin(i.rest.x*1457.+i.rest.y*135.+3.58*edge.g);
        float t=saturate(i.rest.y/.136);
        float3 ribColor=lerp(float3(.102,.204,.201),float3(.188,.372,.352),
                             saturate(.59*t+.34*edge.r+.29*rib));
        float coral=smoothstep(.634,.95,t+.04*sin(233.*i.rest.x)+.083*(pore.r-.5));
        float3 pigment=lerp(ribColor,float3(.66,.282,.193),coral);
        float ridge=saturate(5.*(i.color.r-.42));
        c=lerp(pigment*.621,pigment,ridge);
        c*=.704+.327*edge.y+.27*rib+.382*(pore.z-.5);
        c+=float3(.226,.203,.146)*(.49+.51*t)*smoothstep(.917,.994,rib)*ridge;
        mat.normal=normalize(n+.185*(pore.xyz-.5)+.106*(edge.rgb-.5));
        rough=.267+.104*edge.b-.127*soaked;
    } else if(!hunter && i.kind==58) {
        float owner=item.animation.z;
        float power=saturate(item.animation.w);
        if(item.animation.y==4) {
            power=.069+.939*smoothstep(.478,.932,power);
            float channel=round(i.rest.x/.178)+1.;
            power=smoothstep(.207*channel,.42+.201*channel,power);
        }
        float3 dye=lerp(float3(.167,.819,.776),float3(.974,.449,.121),owner);
        float face=saturate(abs(dot(view,n)));
        float2 chart=i.rest.xz+float2(.69,-.78)*i.rest.y;
        float prism=sin(chart.x*1746.)*sin(chart.y*1887.);
        float ridge=.668+.21*face+.132*prism+.29*(fine.g-.5);
        float light=saturate(power*(.747+.18*face)+.049);
        c=dye*(.368+.856*light)*ridge;
        c+=float3(.203,.24,.246)*(.061+.913*pow(1.-face,3.));
        emissive=.03+.927*light;
        rough=.19;
    } else if(!hunter && i.kind==46) {
        float pulse=.5+.5*cos(f.eyeTime.w*(f.beacon.w==4.?9.1:3.6));
        float3 signal=f.beacon.w==2.?float3(.23,1.,.96):f.beacon.w==3.?float3(1.,.41,.097):
                      f.beacon.w==4.?float3(1.,.28,.095):float3(.95,.87,.63);
        c=f.beacon.w>0.?signal*(1.25+.94*pulse):float3(.197,.234,.21);
        // Each stair sees seven lights per role. Alternate between the
        // near and far pairs, one half-second per lamp. The central lens
        // and door lamps signal the occupant even after a role swap.
        float2 offset=p.xz-f.beacon.xz;
        float ring=dot(offset,offset);
        if(f.beacon.w>0. && ring>3.71 && ring<4.96 && abs(p.y-f.beacon.y)<.09) {
            float angle=atan2(offset.y,offset.x);
            float cell=floor(angle*4.4563384+.5);
            cell+=cell<0.?28.:0.;
            float farSide=step(14.,cell);
            float slot=cell-14.*farSide;
            bool human=slot<7.;
            float index=(human?6.-slot:slot-7.)*2.+farSide;
            float level=saturate((human?f.control.x:f.control.y)*14.-index);
            float3 color=human?float3(.058,.931,.894):float3(1.,.399,.066);
            float3 inactive=lerp(float3(.281,.278,.251),color,.091);
            c=lerp(inactive,color*(1.267+.384*pulse),smoothstep(.0,.88,level));
        }
        emissive=f.beacon.w>0.?1.:.133;
        rough=.28;
    } else if(i.kind==7||i.kind==8||i.kind==23){
        c=i.color;
        if(i.kind==8)c=lerp(c,float3(.33,.91,.86),f.state.x);
        emissive=i.kind==23?1.0+.18*sin(f.eyeTime.w*4):1.;
        if(item.animation.y==3) {
            if(item.animation.w>=1.)c=float3(.21,1.,.79);
            if(item.animation.z>.5){emissive=.035;c=float3(.121,.172,.157);}
        }
    } else if(hunter && i.kind==29) {
        float3 q=i.rest;
        float axis=length(float2(q.x*.76,q.z-.045));
        float rings=axis*187.+q.y*254.+4.51*patch+.66*sin(q.y*107.+q.x*63.);
        bool skull=i.uv.x<.032 && q.y>1.581 && abs(q.x)<.143;
        // Run fine growth along the keel. Two crossing regular waves
        // made the lower jaw look woven, especially from the side.
        float3 matrixCoord=float3(q.x+.38*q.z,.87*q.y-.57*q.z,q.z+.34*q.y);
        float4 nacre=grainAt(matrixCoord*float3(73.,143.,83.));
        if(skull)rings=matrixCoord.y*294.+matrixCoord.x*84.+2.7*nacre.r+1.68*patch;
        float striae=sin(rings+.35*sin(rings*3.1))*.5+.5;
        float growth=skull?nacre.b:grain4(float2(axis*385.+q.y*18.,rings*2.8)).g;
        float scar=smoothstep(.46,.75,patch)*smoothstep(.55,.78,flake.g);
        float flint=smoothstep(.24,.82,.48*flake.r+.52*patch);
        float2 along=float2(atan2(q.z+.14,q.y-1.591)*11.4,q.x*119.);
        float4 pits=grain4(along*3.74+fine.rg*.21);
        float stain=bandNoise(along*.53+fine.rg*.123);
        float worn=smoothstep(.46,.77,.47*stain+.31*fine.g+.22*growth);
        c=lerp(c,i.color,.65)*(.789+.123*striae+.234*flint+.32*(growth-.5));
        c*=lerp(float3(.79,.66,.51),float3(1.09,1.085,1.07),smoothstep(.16,.69,stain));
        float pit=smoothstep(.57,.83,pits.b)*smoothstep(.61,.78,pits.a)*worn;
        c*=1.-.87*pit;
        float stripe=0;
        if(q.y>1.53 && abs(q.x)<.131 && q.z<.119) {
            float width=.0025+.0176*smoothstep(1.617,1.788,q.y);
            float offset=.0026*sin(24.*q.z)+.0041*(stain-.5)+.0013*(pits.b-.5);
            float mid=abs(q.x+offset);
            stripe=(1.-smoothstep(width*.65,width*1.11,mid))*smoothstep(1.625,1.677,q.y);
            c*=1.-.22*(1.-smoothstep(width,2.21*width,mid));
            c=lerp(c,float3(.053,.048,.063)*(.58+.39*stain+.29*growth),stripe*(1.-.12*pit));
            float fleck=smoothstep(.72,.95,pits.r)*smoothstep(.62,.76,stain);
            c+=float3(.267,.25,.21)*fleck;
        }
        c=lerp(c,float3(.252,.194,.132),scar*.49*(1.-stripe));
        float4 etch=grainAt(q*float3(263.,252.,279.));
        float4 layers=grainAt(q*float3(474.,607.,582.)+.37*etch.xyz);
        float rim=smoothstep(.60,.85,.63*layers.x+.37*etch.w);
        float growthLine=sin(4.514*rings+.58*etch.x+1.43*growth)*.5+.5;
        float lineStrength=1.-smoothstep(.00076,.0027,max(length(ddx(i.pos)),length(ddy(i.pos))));
        c*=.804+.189*etch.b+.143*layers.g+.176*growthLine*lineStrength;
        c*=1.-.46*rim;
        c*=lerp(float3(1.066,1.019,.971),float3(.607,.635,.721),stripe);
        c+=float3(.05,.088,.12)*pow(1.-saturate(dot(n,view)),2.);
        mat.normal=normalize(n+(mat.normal-n)*.66+(fine.rga-.5)*.212+(pits.gbr-.5)*(.11+.53*pit));
        mat.occlusion=lerp(1.,mat.occlusion,.27);
        rough=.171+.138*patch+.063*growth+.129*pit+.082*(layers.y-.52);
        if(i.uv.x>.032) {
            // Layering runs out from the root of each plate. The larger
            // corrugations coincide with the ridges in the exported shell.
            float2 st=float2((i.uv.x-.52)/.465,(i.uv.y-.12)/.84);
            float4 warp=grain4(st*float2(31.,9.));
            float front=st.y+.0168*(warp.y-.49)+.0067*(etch.w-.5);
            float span=fwidth(front);
            float relief=.5+.5*cos(37.6991*front);
            float striation=.5+.5*cos(119.*front+.61*warp.r);
            float edge=pow(striation,5.)*(1.-smoothstep(.012,.05,span));
            float film=smoothstep(.18,.79,st.y)*(.31+.48*warp.z+.22*growth);
            float3 pearl=i.color*lerp(float3(.94,.88,.81),float3(1.09,1.08,1.08),film);
            pearl*=.859+.093*relief+.197*edge+.123*etch.r;
            c=lerp(c,pearl,.449-.157*scar);
            c+=float3(.062,.086,.112)*pow(1.-saturate(dot(n,view)),2.83);
            float3 ridge=ddx(i.pos)*ddx(front)+ddy(i.pos)*ddy(front);
            mat.normal=unitOr(lerp(n,mat.normal,.45)+unitOr(ridge,float3(0,0,0))
                              *(.051*sin(37.6991*front)+edge*.124),n);
            float calcite=pow(saturate(.415+.39*warp.z+.241*layers.w),4.);
            c+=float3(.071,.075,.093)*calcite*(.479+.521*film);
            rough=clamp(.215+.121*warp.x+.146*scar-.087*edge-.056*calcite,.137,.495);
        } else if(skull) {
            float mantle=smoothstep(1.626,1.78,q.y);
            float3 ivory=i.color*lerp(float3(.848,.759,.667),float3(1.073,1.038,1.04),mantle);
            float calcite=.927+.083*growth+.068*striae+.15*(etch.w-.5);
            c=lerp(c,ivory*calcite,.584*(1.-stripe)*(1.-.66*scar));
            c+=stripe*float3(.021,.018,.023)*(.32+.66*striae);
            // Darker, almost translucent growth along the temporal suture.
            // The protected underside picks up the copper of the gill roots.
            float temple=abs(q.x)-.089+.19*(q.z+.29)-.32*(q.y-1.727);
            float down=smoothstep(-.312,-.263,q.z)*(1.-smoothstep(1.713,1.829,q.y));
            float buried=smoothstep(-.019,.018,temple+.008*(etch.b-.5))*down;
            float terraces=smoothstep(.46,.84,stain*.667+etch.y*.333);
            float lip=exp(-abs(temple+.006*(growth-.5))*187.)*down;
            float3 brim=lerp(float3(.172,.156,.134),float3(.401,.306,.223),terraces);
            c=lerp(c,brim,.706*buried);
            c+=lip*float3(.121,.081,.047);
            float4 grit=grainAt(q*float3(791.,653.,874.)+layers.agr*.73);
            float4 grain=grainAt(matrixCoord*float3(143.,492.,183.)+nacre.yxw*.83);
            float growthRing=2.*grain.b-1.;
            float mineral=smoothstep(.57,.82,.46*nacre.r+.37*grain.g+.17*etch.w);
            float pore=smoothstep(.635,.829,.64*grit.g+.36*etch.b)*lineStrength;
            c*=lerp(float3(.987,.961,.946),float3(.793,.643,.461),mineral);
            c*=1.-.48*pore;
            c+=float3(.083,.079,.056)*smoothstep(.687,.866,grit.z*.78+layers.x*.22);
            float rime=.57*grit.a+.43*layers.g;
            c*=.875+.26*rime+.113*growthRing*lineStrength;
            // The warm folds at the edge of the orbit are translucent and
            // lie under the heavy brow. Pigment thins over the bridge.
            float2 orbital=float2(abs(q.x)/.917-.071,q.y-1.681);
            orbital.y-=orbital.x*.535;
            float arc=length(orbital*float2(1.12,.91));
            float hood=(1.-smoothstep(.017,.039,arc))*smoothstep(.257,.306,-q.z);
            c*=1.-float3(.206,.279,.322)*hood;
            float bead=smoothstep(.665,.88,grit.x*.52+etch.g*.29+layers.r*.19);
            c*=1.-.28*bead*lineStrength;
            mat.normal=normalize(lerp(n,mat.normal,.29-.099*mantle)+
                                 lineStrength*((grit.gba-.5)*(.143+.211*pore)+.126*growthRing*(etch.gba-.5)));
            rough=clamp(.14+.095*growth+.086*pits.g+.149*pit,.137,.457);
        }
    } else if(hunter && (i.kind==30||i.kind==31)) {
        float3 q=i.rest;
        float3 dx=ddx(i.pos),dy=ddy(i.pos);
        float pixel=max(length(dx),length(dy));
        float detail=1.-smoothstep(.0018,.007,pixel);
        float4 hide=grainAt(q*float3(69.,42.,78.));
        float4 spots=grainAt(q*float3(194.,156.,168.)+.44*hide.wxy);
        float4 pores=grainAt(q*float3(529.,621.,598.)+.55*spots.xwz);
        float4 micro=grainAt(q*float3(1080.,1552.,1210.));
        float3 planes=abs(normalize(i.restNormal));
        planes*=planes;
        float seams=dot(planes,float3(leatherWear(q.zy),leatherWear(q.xz),leatherWear(q.xy)));
        float crest=(dot(dx,ddx(n))+dot(dy,ddy(n)))/max(1.e-9,dot(dx,dx)+dot(dy,dy));
        float pore=smoothstep(.24,.743,pores.g);
        float crevice=saturate(smoothstep(24.,87.,-crest)*.42+(1.-i.openness)*.68);
        float coarse=.26*hide.y+.34*spots.x+.186*seams+.214*pores.z;
        float fleck=smoothstep(.6,.804,pores.r*.62+spots.w*.25+hide.r*.13);
        float3 bite=(micro.xyw-.5)*.272*detail+(pores.zxy-.5)*(.158+.174*detail);
        mat.normal=unitOr(mat.normal+bite+(spots.yzx-.5)*.20,n);
        mat.occlusion*=.81+.19*coarse;
        rough=clamp(.201+.14*(pores.g-.3)+.194*(seams-.5)+.141*(hide.y-.32),.162,.542);
        if(i.kind==31) {
            // Broken ochre pigment follows the leading tendon on the thigh
            // and upper arm. Two irregular banks of small scales sit along it.
            float limb=smoothstep(1.033,1.18,q.y);
            float medial=.244-.33*(q.y-.611)+.025*sin(q.y*8.);
            float lateral=.34-.45*(q.y-1.227);
            float center=lerp(medial,lateral,limb);
            float lowArm=.391-.029*sin(q.y*7.+.72);
            center=lerp(center,lowArm,smoothstep(.277,.342,abs(q.x))*(1.-limb));
            float off=abs(q.x)-center+.047*q.z+.011*sin(q.y*37.+3.*q.z);
            float3 warp=q*float3(47.,26.,45.);
            float4 split=grainAt(warp+.56*spots.xyz+.24*hide.xwy);
            float edge=abs(off+.032*(split.g-.5)+.012*(spots.g-.5));
            float tint=.63*split.x+.24*hide.z+.13*pores.z;
            float stripe=(1.-smoothstep(.004,.021,edge))*smoothstep(.18,.54,tint);
            stripe*=smoothstep(.15,.62,q.y)*(1.-smoothstep(1.33,1.462,q.y));
            float stain=smoothstep(.525,.78,.4*split.w+.37*spots.r+.23*pores.z);
            float island=smoothstep(.48,.746,.517*split.g+.34*hide.y+.143*spots.b);
            float bank=smoothstep(.53,.726,.43*split.w+.29*hide.w+.28*spots.r);
            float seed=saturate(stripe*(.714+.37*island)+.41*stain+.35*fleck+.072*seams);
            seed+=smoothstep(.112,.242,abs(q.x))*bank*(.089+.46*island);
            float3 flesh=lerp(i.color,float3(.17,.167,.18),.273);
            float red=smoothstep(.021,.098,i.color.r-i.color.b);
            flesh*=.479+.36*seams+.56*coarse+.22*pore+.244*spots.x;
            float3 pale=lerp(float3(.376,.276,.211),float3(.816,.706,.532),coarse);
            c=lerp(flesh,pale,saturate(seed)*(1.-.89*red));
            c*=1.026+.115*coarse;
            c*=1.-.52*crevice;
            c+=float3(.12,.116,.109)*fleck*(1.-red)*detail;
            rough+=.081*crevice;
            // The pigment on the back of the hand breaks into thin lines
            // toward the wrist. Fluid gathers in the deep interdigital folds.
            float palm=smoothstep(.27,.346,abs(q.x))*(1.-smoothstep(.642,.818,q.y));
            float heel=1.-smoothstep(.097,.217,q.y);
            float extremity=max(palm,heel);
            float warm=smoothstep(.027,.115,i.color.r-i.color.b);
            float sole=1.-smoothstep(-.85,.043,i.restNormal.x*sign(q.x));
            float3 pad=lerp(float3(.194,.177,.209),float3(.328,.239,.193),sole*.72+warm*.28);
            float3 top=pale*float3(1.01,1.058,1.19);
            float veins=smoothstep(.625,.839,.53*split.r+.29*hide.b+.18*spots.z);
            float3 skinColor=lerp(pad,top,saturate(.34*veins+.26*bank*island+.16*stripe+.099*fleck));
            skinColor*=.79+.472*coarse+.102*pore+.11*island;
            skinColor=lerp(skinColor,i.color,.232+.41*warm);
            c=lerp(c,skinColor*(1.-.766*crevice),extremity*.87);
            mat.normal=normalize(lerp(mat.normal,n,extremity*.43));
            rough=lerp(rough,.147+.074*coarse+.142*crevice,extremity);
        } else {
            c=i.color*(.66+.26*seams+.45*coarse+.20*spots.b);
            c*=1.-.56*crevice;
            c+=float3(.205,.129,.073)*(.53*fleck+.16*spots.z);
            mat.normal=unitOr(n+.46*(mat.normal-n),n);
        }
        if(i.kind==30&&i.uv.x>.024) {
            // Veins run down the membrane between the rays. The free edge
            // is thinner and warmer, reaching further up at each torn bay.
            float2 st=float2((i.uv.x-.04)*14./.94,i.uv.y);
            float4 veil=grain4(st*float2(11.,60.)+fine.rg*.2);
            float4 mottled=grain4(st*float2(29.,87.));
            float thin=smoothstep(.831,1.103,st.y+.071*veil.g+.048*sin(st.x*4.56));
            float edgeColor=smoothstep(.906,1.018,st.y+.034*veil.y+.024*flake.r);
            float vein=abs(frac(st.x+.056*veil.x+.014*mottled.z)-.5);
            float glow=smoothstep(.385,.49,vein);
            float pepper=smoothstep(.58,.79,mottled.w)*smoothstep(.37,.77,veil.g);
            float3 ink=lerp(float3(.069,.106,.142),float3(.241,.342,.334),veil.y);
            c=lerp(ink,float3(.348,.189,.113),thin*.648);
            c=lerp(c,float3(.492,.242,.212),edgeColor*.73);
            c+=float3(.316,.202,.124)*(.81*glow+.22*pepper+.29*thin*veil.r);
            c*=.761+.26*veil.w+.277*mottled.b-.57*pepper;
            // The edges between the folds transmit light. Let the darker
            // ray break it up, like the ribs of a wet fan.
            float rib=1.-smoothstep(.014,.088,.5-vein);
            c*=1.-.216*rib;
            float root=1.-smoothstep(.016,.35,st.y-.026*veil.b-.032*glow);
            float copper=glow*(.64+.35*mottled.r);
            c=lerp(c,float3(.31,.238,.163)*(.563+.537*veil.r+.44*copper),.649*root);
            c+=float3(.073,.095,.092)*pow(saturate(.5+.49*cos(st.x*6.2832+.47)),3.)*(1.-thin);
            float streak=grain4(st*float2(53.,13.)+float2(.45*veil.r,.091)).a;
            float cell=1.-smoothstep(.007,.081,abs(.51-.62*mottled.z-.38*veil.x));
            c+=float3(.176,.122,.086)*streak*glow+.173*fleck*thin;
            c*=1.-.36*cell*thin;
            float2 tissue=float2(st.x*19.8+sin(st.y*59.)*.31,st.y*24.);
            float4 filament=grain4(tissue+.46*veil.zw);
            float lacing=1.-smoothstep(.025,.063,abs(.53-dot(filament.rg,float2(.718,.282))));
            c*=1.-(.18+.13*thin)*lacing;
            c+=float3(.088,.119,.127)*pow(.23+.77*filament.x,5.)*(1.-thin);
            mat.normal=normalize(n+.146*(mottled.rgb-.5)+.157*(veil.gbr-.5)+.108*(filament.bgr-.5));
            // A ray is mostly opaque. The thin film lets a second, softer
            // sky reflection show through the folds between adjacent rays.
            mat.occlusion=lerp(.72,.966,thin);
            float ribbons=.5+.5*cos(6.283185*(st.x*4.+.162*st.y+.102*veil.x));
            float silk=smoothstep(.83,.985,ribbons)*smoothstep(.17,.62,st.y);
            c+=float3(.117,.108,.092)*silk*(.28+.75*streak);
            rough=.132+.173*veil.x;
        }
    } else if(hunter && i.kind==24) {
        float lowerNeck=(1.-smoothstep(1.542,1.576,i.rest.y))*smoothstep(-.122,-.089,i.rest.z);
        c=lerp(c,float3(.488,.29,.208)*(.92+.15*flake.y),lowerNeck);
        // The two vermilion borders have different curvature. Cut the
        // lip furrows across those borders in metric, undeformed space.
        float mouthX=abs(i.rest.x-.00052);
        float u=mouthX/.0252;
        float lipLine=1.56924+.00103*sin(3.715*u)+.00049*tanh(i.rest.x*91.);
        float above=i.rest.y-lipLine;
        float crest=exp(-pow((mouthX-.0073)*153.,2.));
        float breadth=lerp(.0111,.00788+.00274*crest,smoothstep(-.001,.001,above));
        float lipRadius=length(float2(u,above/breadth));
        float lips=(1.-smoothstep(.851,1.14,lipRadius))*(1.-smoothstep(-.151,-.145,i.rest.z));
        float2 eyeDelta=float2(abs(i.rest.x)-.031,i.rest.y-1.637);
        float orbit=exp(-dot(eyeDelta/float2(.025,.013),eyeDelta/float2(.025,.013)));
        float cheek=smoothstep(.025,.064,abs(i.rest.x))*(1.-smoothstep(.025,.055,abs(i.rest.y-1.616)));
        float seam=exp(-pow(above*1024.,2.));
        float bow=smoothstep(-.001,.003,above);
        float2 ridges=float2(i.rest.x*(814.+8210.*above),above*145.);
        float4 furrow=grain4(ridges+.56*grain4(ridges*.54).bg);
        float channel=smoothstep(.5,.85,furrow.g);
        float3 dye=lerp(float3(.414,.227,.193),float3(.271,.142,.126),bow);
        c=lerp(c,dye,lips*.82);
        c*=1.-lips*(.071*bow+.372*seam+.131*channel);
        c*=1.-.214*exp(-pow((mouthX-.0233)*411.,2.)-pow((above-.00014)*673.,2.));
        c*=1.-.174*exp(-pow((i.rest.y-1.5576)*557.,2.)-pow(mouthX*82.,2.));
        float2 alar=float2(abs(i.rest.x)-.00859,i.rest.y-1.59437);
        float nostril=1.-smoothstep(.22,1.016,length(alar/float2(.00484,.00267)));
        c*=1.-.747*nostril*(1.-smoothstep(-.157,-.145,i.rest.z));
        float3 uv=i.rest*float3(1350.,1460.,1330.);
        float4 pore=grainAt(uv);
        c*=.87+.132*pore.g+.131*grainAt(uv*.19).x;
        float4 marks=grainAt(uv*.41);
        float fleck=smoothstep(.681,.854,marks.b)*smoothstep(.396,.729,pore.r);
        float arch=exp(-pow((i.rest.y-1.619)*63.,2.))*smoothstep(.008,.029,abs(i.rest.x));
        c*=1.-.422*fleck*saturate(.428*cheek+.84*arch);
        c*=1.+.07*cheek-.061*orbit+.084*(fine.r-.5);
        float pigment=.65*grainAt(uv*.024).r+.35*grainAt(uv*.067).z;
        c*=lerp(float3(.926,.896,.86),float3(1.079,1.042,1.038),pigment);
        float grain=grain4(float2(i.rest.x*770.+i.rest.z*278.,i.rest.y*69.)).x;
        c*=1.+.347*(grain-.5)*lips;
        float2 philtrum=float2(i.rest.x/.0044,(i.rest.y-1.584)*228.);
        c*=1.-.103*exp(-dot(philtrum,philtrum));
        mat.occlusion=1.;
        // Use continuous head space, including at the side of the face.
        float3 cut=float3(furrow.x-.5,furrow.y-.5,0.)*float3(.196,.053,.013);
        mat.normal=normalize(mat.normal+(pore.xyz-.5)*.189+cut*lips);
        float jaw=smoothstep(.036,.073,abs(i.rest.x))*(1-smoothstep(1.583,1.643,i.rest.y));
        c*=1.-jaw*.082;
        c*=float3(1.003,.969,.919);
        float temple=smoothstep(1.646,1.697,i.rest.y)*(1.-smoothstep(-.101,-.03,i.rest.z));
        float ridge=exp(-pow(i.rest.x*93.,2.))*smoothstep(1.592,1.623,i.rest.y);
        float polish=saturate(.36*temple+.49*ridge+.25*cheek);
        rough=.343+.046*lips-.129*polish+.109*pore.y+.105*channel*lips;
        // Light wraps around the orbital rim but the lashes shade the lids.
        float socket=exp(-pow(eyeDelta.x*56.,2)-pow((eyeDelta.y-.003)*315.,2));
        float cheekBone=exp(-pow((abs(i.rest.x)-.044)*34.,2)-pow((i.rest.y-1.615)*79.,2));
        float hollow=exp(-pow((abs(i.rest.x)-.055)*58.,2)-pow((i.rest.y-1.584)*56.,2));
        c*=1.-.057*socket+.033*cheekBone-.074*hollow;
        float lidArea=exp(-pow(eyeDelta.x*58.,2.)-pow((i.rest.y-1.633)*112.,2.));
        float corner=exp(-pow((abs(i.rest.x)-.0172)*223.,2.)-pow((i.rest.y-1.632)*266.,2.));
        c=lerp(c,float3(.50,.287,.215),.143*lidArea);
        c*=1.+.112*lidArea-.067*corner;
        // Thin areas over bone reflect more of the cool sky. The mouth,
        // cheeks and nasal wings retain a warmer diffuse response.
        float heat=saturate(.41*cheekBone+.62*lips+.29*exp(-dot(alar,alar)*5900.));
        c*=lerp(float3(.986,1.,1.013),float3(1.116,.942,.901),heat);
        float bx=saturate((abs(i.rest.x)-.0116)/.0448);
        float browY=1.64307+.00737*sin(bx*2.8)-.00387*pow(bx,4.)+.00116*sign(i.rest.x)*bx;
        browY-=f.field.x*(.0019*sin(bx*3.14159265)+.00061*sign(i.rest.x)*bx);
        float fold=1.6274+.0029*cos(126.*(abs(i.rest.x)-.013));
        float rim=exp(-pow(eyeDelta.x*57.,2.)-pow((i.rest.y-fold)*918.,2.));
        float pit=exp(-pow(eyeDelta.x*49.,2.)-pow((i.rest.y-1.6258)*172.,2.));
        c*=1.-.065*rim-.029*pit;
        float4 lids=eyeRim(i.rest.x);
        float lower=lids.x,upper=lids.y,vault=lids.z;
        float blink=eyeClosure();
        float topLine=exp(-pow((i.rest.y-upper)*(746.+947.*blink),2.));
        float under=exp(-pow((i.rest.y-lower)*1084.,2.));
        float crease=exp(-pow((i.rest.y-upper-.00324*vault)*619.,2.));
        float surround=vault*(1.-smoothstep(-.125,-.117,i.rest.z));
        float rolled=saturate((i.rest.y-upper)/max(.0001,.00518*sqrt(vault)));
        float lid=blink*surround*smoothstep(.02,.28,rolled)*(1.-smoothstep(.54,1.,rolled));
        c=lerp(c,float3(.51,.287,.218)*(.93+.15*pore.y),lid*.52);
        c*=1.-surround*(.51*topLine+(.46-.39*blink)*crease+.166*under);
        mat.normal=normalize(lerp(mat.normal,n,.82*lid));
        float shelf=exp(-pow((i.rest.y-lower+.00089)*1064.,2.));
        c*=1.+.298*shelf*surround;
        rough=lerp(rough,.192,surround*(.58*shelf+.34*under));
        float brow=(1.-smoothstep(.0038,.0085,abs(abs(i.rest.x)-.035)-.016))*
            exp(-pow((i.rest.y-browY)/(.00312-.00122*bx),2.))*(1.-smoothstep(-.12,-.09,i.rest.z));
        // Underlying short fibres fill out the arc when the longer
        // individual brow hairs project to less than a pixel.
        float root=abs(i.rest.x);
        float distanceBrow=i.rest.y-browY;
        float2 fibers=float2(root*702.-distanceBrow*(544.+1760.*bx),root*197.+distanceBrow*1522.);
        float2 extent=fwidth(fibers);
        float strand=lerp(grain4(fibers).b,.54,smoothstep(.46,1.34,max(extent.x,extent.y)));
        float density=smoothstep(.009,.018,root)*(1.-smoothstep(.041,.057,root));
        float border=1.-smoothstep(.46,1.49,abs(distanceBrow-.00084+.00109*strand)/(.00334-.00161*bx));
        c*=1.-.113*brow-(.182+.279*strand)*border*density*(1.-smoothstep(-.12,-.09,i.rest.z));
        float nasalShadow=exp(-pow((abs(i.rest.x)-.008)*105.,2.)-pow((i.rest.y-1.589)*314.,2.));
        float bridge=exp(-pow((abs(i.rest.x)-.015)*159.,2.)-pow((i.rest.y-1.596)*172.,2.));
        c*=1.-.272*nasalShadow+.094*bridge;
    } else if(hunter && i.kind>=25 && i.kind<=28) {
        c=i.color;
        mat.normal=n;mat.occlusion=1.;rough=i.kind==25?.52:.23;
        if(i.kind==25) {
            float fiber=grain4(float2(i.rest.x*1860.,(i.rest.y+i.rest.z)*174.)).x;
            rough=.42+.31*fiber;
            c*=.76+.41*fiber;
            mat.normal=normalize(n+(fine.gbr-.5)*.091);
            mat.occlusion=.81;
        }
        // One wet surface spans the eye. Move the iris behind the clear
        // cornea without moving a bead or a glint up through the eyelid.
        if(item.animation.y==1 && i.kind==26) {
            float2 q=i.uv-fixation(i.rest);
            float glance=f.kestrel.x;
            q.x*=rsqrt(1.-.65*glance*glance);
            float radius=length(q);
            float phi=atan2(q.y,q.x);
            float edge=clamp(.56*fwidth(radius),.000074,.00091);
            float spokes=grain4(float2(phi*23.,radius*512.)).r;
            float4 fibers=grain4(float2(phi*56.+1.4*spokes,radius*736.));
            float ridge=.39*spokes+.41*fibers.g+.2*fibers.r;
            float3 iris=lerp(float3(.101,.043,.026),float3(.496,.286,.174),ridge);
            float collarette=exp(-pow((radius-.0033-.00064*ridge)*3762.,2.));
            iris*=1.+.279*collarette-.78*smoothstep(.00451,.00638,radius);
            iris=lerp(float3(.031,.021,.017),iris,smoothstep(.00201-edge,.00236+edge,radius));
            float tissue=smoothstep(.00608-edge,.00661+edge,radius);
            float medial=sign(i.rest.x)*i.rest.x;
            float pink=smoothstep(.0064,.0146,abs(medial-.03146));
            float vein=grain4(i.rest.xy*float2(305.,753.)+3.73*fibers.gb).r;
            float3 sclera=lerp(float3(.643,.591,.52),float3(.494,.303,.257),pink);
            sclera.gb*=1.-.15*smoothstep(.61,.933,vein)*pink;
            c=lerp(iris,sclera,tissue);
            c*=1.024-.073*smoothstep(-.0037,.0039,q.y)-.082*pink;
            c+=float3(.031,.021,.014)*collarette*saturate(.31-q.y*188.);
            rough=.084;
        }
        if(item.animation.y==2&&i.kind==27) {
            // The cornea is unwrapped from tear duct to temple on both
            // sides. Turn the pupil within the aperture and keep the wet
            // reflections on the outer lens, independent of the gaze.
            float2 disc=i.uv*2.-1.;
            float side=sign(i.rest.x);
            float when=item.animation.z>1.5?f.departure.z:f.eyeTime.w;
            float look=tanh(3.72*sin(1.21*when+.37*sin(3.4*when)));
            float4 intent=item.animation.z>1.5?0.:f.mantle;
            float2 gaze=float2(-.126+side*(.517*intent.x+.049*look*(1.-intent.z)),
                               -.092+.49*intent.y+.023*sin(when*3.41));
            float2 irisPoint=disc-gaze;
            irisPoint.x*=1.336;
            float phi=atan2(irisPoint.y,irisPoint.x),radius=length(irisPoint);
            float4 rays=grain4(float2(phi*31.,radius*7.));
            float bronze=.44*rays.x+.56*grain4(float2(phi*67.+.28,radius*2.91)).y;
            float iris=smoothstep(.439,.537,radius)*(1.-smoothstep(.727,.916,radius));
            c=lerp(float3(.032,.031,.034),float3(.251,.17,.078)*(.36+.686*bronze),iris);
            c*=.97-.56*smoothstep(-.174,.512,disc.y);
            rough=.084;
            mat.normal=normalize(n+.006*(fine.rgb-.5));
        }
        if(i.kind==28)emissive=item.animation.y==2?.52:.815;
    } else if(!hunter && i.kind==60) {
        // Uneven layers of nacre. Vary the interference colour across
        // each growth line, with a narrow highlight at grazing angles.
        float facing=saturate(dot(n,view));
        float r=.64*i.rest.z+.29*i.rest.x-.104*i.rest.y+.061*flake.y;
        float stream=bandNoise(float2(r*9.8,i.rest.y*1.753)+.83*patch);
        float ridge=.5+.5*cos(53.78*r+3.86*stream+6.37*patch);
        float phase=5.29*stream+.49*ridge+4.74*(1.-facing)+.47*fine.y;
        float3 film=.5+.5*cos(phase+float3(2.99,1.31,.05));
        float layers=smoothstep(.163,.81,patch+.093*flake.r);
        float lime=smoothstep(.659,.889,.52*flake.y+.21*ridge+.32*fine.r);
        float striae=grain4(float2(r*145.,i.rest.y*14.)+.91*flake.rb).x;
        float pearls=smoothstep(.29,.78,striae*.51+.31*ridge+.28*flake.b);
        float saltMark=1.-smoothstep(.016,.093,abs(p.y-.782+.048*flake.r));
        float low=1.-smoothstep(.337,.931,p.y-.112*flake.b);
        float edge=1.-smoothstep(.01,.207,abs(p.y-f.screen.z));
        float bright=.14+.19*(1.-facing)+.17*pearls;
        c=lerp(i.color,c,.51)*(.571+.249*layers+.141*pearls+.157*fine.b);
        c*=lerp(float3(.676,.731,.779)+bright*film,float3(.91,.842,.716),lime);
        c=lerp(c,float3(.215,.248,.131)*(.74+.31*fine.b),low*(.31+.46*patch));
        c+=float3(.173,.149,.115)*(lime+.62*saltMark)*(.327+.56*fine.g);
        c*=1.-.31*edge;
        mat.normal=normalize(lerp(n,mat.normal,.431)+.081*(fine.arg-.5)+.091*(flake.bra-.5));
        mat.metal=.065+.086*(1.-lime);
        rough=.083+.219*lime+.041*ridge+.121*(1.-layers)+.123*low;
    } else if(!hunter && (i.kind==35||i.kind==36||i.kind==37)) {
        float3 q=i.rest;
        float fall=bandNoise(float2(q.x*.45+q.z*1.29,q.y*.3)+.2*flake.rg);
        float salt=bandNoise(float2(q.z*3.5,q.y*.75)+q.x*.79);
        float crust=smoothstep(.28,.79,fall*.68+salt*.32);
        float moss=smoothstep(.46,.77,.49*fall+.24*patch+.21*up+.18*flake.b);
        float streak=grain4(float2((q.z+.62*q.x)*21.47,q.y*.961)+.18*flake.rb).b;
        moss=smoothstep(.321,.91,moss*.76+streak*.193+.12*fine.r);
        if(i.kind==36)moss=.91;
        c=lerp(i.color,c,.74)*(.362+.78*crust+.16*fine.g+.229*streak);
        float3 lichen=lerp(float3(.067,.117,.068),float3(.374,.362,.145),.49*patch+.51*flake.b);
        c=lerp(c,lichen,moss*.92);
        mat.normal=normalize(mat.normal+.26*(fine.gra-.5));
        rough=.19+.38*patch+.23*moss;
        if(i.kind==37)c*=.32+.28*up;
        if(i.kind==36) {
            c=lerp(lichen,i.color,.63)*(.38+.61*fine.b+.46*streak);
            mat.normal=normalize(n+.114*(fine.rgb-.5));
            rough=.149+.181*fine.a;
        } else {
            float minerals=smoothstep(.44,.68,.54*streak+.246*fine.r+.21*salt);
            float ledge=saturate(.09+.84*up+.38*minerals);
            c*=.72+.38*minerals+.072*fine.b;
            rough=lerp(rough,.135+.083*fine.r,ledge*(1.-.65*moss));
        }
    } else if(!hunter && (i.kind==38||i.kind==62)) {
        // The thin centre transmits warm light. Layered edges thicken
        // toward the calyx and branching veins absorb some of the glow.
        float2 uv=i.uv;
        float facing=saturate(dot(n,view));
        float4 thread=grain4(uv*float2(179.,48.));
        float4 pigment=grain4(uv*float2(37.,9.));
        float fall=saturate(1.-abs(uv.y-.456)*1.91);
        float shell=smoothstep(.097,.716,fall+.054*thread.r);
        float branch=abs(frac(uv.x*18.+1.15*sin(3.*uv.y)+.38*pigment.g+.053*thread.b)-.5);
        float vein=(1.-smoothstep(.006,.035,branch))*(1.-smoothstep(.2,.73,uv.y));
        float bloom=.966+.034*sin(1.67*f.eyeTime.w+.73*i.rest.z);
        float hot=pow(facing,1.42);
        float core=.059+.817*hot*(.183+.817*shell);
        float filter=.73+.24*thread.y+.14*pigment.r-.166*vein;
        c=lerp(float3(.364,.097,.027),float3(1.103,.703,.314),saturate(core));
        c*=bloom*filter*(.671+.329*shell);
        if(i.color.g<.79)c=float3(.797,.438,.135);
        if(item.animation.y==4) {
            float streak=grainAt(i.rest*81.).g;
            c*=.173+.937*smoothstep(.207,.827,item.animation.w)*(.361+.939*streak);
        }
        emissive=.78+.19*shell;
        if(i.kind==62 || i.color.b>.578) {
            float2 local=float2(p.z*.73+p.x*.38,p.y+p.x*.37);
            float2 marbling=grain4(local*float2(13.,7.)).bg-.5;
            float2 field=local*float2(19.,14.)+marbling*.43;
            float crack=abs(noise(field)-.481);
            float secondary=abs(noise(field*2.617+.197*thread.gb)-.566);
            float lobes=1.-smoothstep(.011,.05,crack);
            float dendrite=(1.-smoothstep(.003,.063,secondary))*smoothstep(.017,.17,.21-crack);
            float pulp=.37*thread.g+.26*pigment.b+.37*noise(field*.317);
            float3 stain=lerp(float3(.266,.051,.014),float3(1.156,.947,.473),saturate(1.3*pulp-.1));
            float thickness=smoothstep(.034,.265,min(uv.x,1.-uv.x))*smoothstep(.021,.196,min(uv.y,1.-uv.y));
            c*=lerp(float3(.399,.236,.162),float3(.82,.756,.681)+.56*stain,thickness);
            c*=.963-.243*lobes-.131*dendrite;
            emissive=.731+.23*thickness;
        }
        rough=.197;
    } else if(!hunter && i.kind==33) {
        float wear=smoothstep(.63,.86,flake.y*.58+fine.r*.42);
        c=lerp(i.color,c,.37);
        c*=.87+large*.17+fine.g*.06;
        c=lerp(c,float3(.52,.5,.46),wear);
        mat.metal=lerp(.065,.81,wear);
        rough=.49-.17*soaked+.1*large;
    } else if(!hunter && i.kind==63) {
        // The ink, backing and glass share the chart authored in metres.
        // Read centimetres above the apron, metres per second, and Celsius.
        float cell=floor(i.uv.x*3.);
        float2 uv=(float2(frac(i.uv.x*3.),i.uv.y)-.5)*(.276/.135);
        float radial=length(uv);
        float gust=cos(.49*f.eyeTime.w+.1585);
        float breeze=length(float2(3.857,1.248)+float2(.552,-.151)*gust);
        float dial=cell==0.?(f.screen.z+.5)/1.5:cell==1.?breeze/8.:.435;
        float angle=4.1887902*(saturate(dial)-.5);
        float2 hand=float2(sin(angle),cos(angle));
        float2 side=float2(hand.y,-hand.x);
        float distance=dot(uv,hand);
        float width=lerp(.033,.009,saturate(distance/.863));
        float aa=max(.001,.63*length(fwidth(uv)));
        float x=dot(uv,side);
        float edge=max(abs(x)-width,max(-.248-distance,distance-.867));
        float needle=1.-smoothstep(-aa,aa,edge);
        float penumbra=abs(x+.028*side.x+.033*side.y)-width;
        float shade=1.-smoothstep(-.015-aa,.054+aa,max(penumbra,max(-.253-distance,distance-.887)));
        float frost=smoothstep(.911,1.,radial);
        float varnish=.838+.072*flake.g+.144*fine.r;
        c=i.color*varnish*(1.-.44*frost)*(1.-.37*shade);
        float3 pointer=distance>.682?float3(.734,.141,.052):float3(.139,.118,.084);
        c=lerp(c,pointer,needle);
        // A slightly convex wet cover continues across every printed stroke.
        float3 lens=normalize(n+.093*float3(uv.x*sign(n.z),uv.y,0));
        mat.normal=lens;
        float glare=smoothstep(.664,.846,dot(reflect(-view,lens),normalize(float3(-.26,.61,.77*sign(n.z)))));
        c+=float3(.073,.086,.094)*glare*(1.-frost);
        rough=.187+.068*frost+.019*fine.r;
    } else if(!hunter && i.kind==34) {
        c=i.color*(.85+fine.r*.16);
        rough=.59;
        mat.metal=.02;
        mat.normal=n;
    } else if(!hunter && i.kind==10)rough=.16;
    if(hunter&&item.animation.y==1&&i.kind==6) {
        // Brushed, rain-polished brass on the coat and harness. Coarse
        // steel maps hide the rolled edges of these millimetre-scale parts.
        float4 tarnish=grainAt(i.rest*153.);
        float oxide=smoothstep(.56,.81,.6*tarnish.x+.4*flake.g);
        c=lerp(i.color*float3(1.23,1.29,1.38),float3(.31,.221,.132),oxide);
        rough=.237+.29*oxide+.105*tarnish.b;
        mat.normal=normalize(n+.068*(tarnish.xyz-.5));
        mat.metal=.83-.41*oxide;
    }
    c*=1.-soaked*.105;
    if(hunter && ((item.animation.y==1 && (i.kind==40 || i.kind==17 || i.kind==41 || i.kind==22)) ||
       (item.animation.y==2 && i.kind==17))) {
        // Signed curvature isolates exposed fold edges. Use the original
        // material coordinates to keep the wear fixed as sleeves deform.
        float3 dx=ddx(i.pos),dy=ddy(i.pos);
        float k=(dot(dx,ddx(n))+dot(dy,ddy(n)))/max(1.e-9,dot(dx,dx)+dot(dy,dy));
        float crest=smoothstep(11.,84.,k);
        float furrow=smoothstep(5.,78.,-k);
        float3 planes=abs(normalize(i.restNormal));
        planes*=planes;
        float fracture=dot(planes,float3(leatherWear(i.rest.zy),leatherWear(i.rest.xz),leatherWear(i.rest.xy)));
        float4 rubble=grainAt(i.rest*float3(128,177,137));
        float4 speck=grainAt(i.rest*float3(657,775,723));
        float grit=.67*grainAt(i.rest*173.+.53*rubble.zxy).g+.33*grainAt(i.rest*320.).w;
        float splash=smoothstep(.59,.80,.49*rubble.r+.38*speck.w+.13*fine.b);
        float grime=smoothstep(.31,.73,.51*grit+.24*flake.y+.25*fine.b);
        float bruised=saturate(.72*furrow+.53*(1.-i.openness));
        float lift=saturate(.31*crest+.33*fracture+.36*grit);
        float scrub=saturate(.16*lift+.61*crest+.25*splash+.15*grime);
        float tint=(.62+.26*fracture+.33*grit+.17*speck.g);
        float grainWeight=1.-smoothstep(.005,.017,max(length(dx),length(dy)));
        float3 grain=(speck.agr-.5)*grainWeight+(rubble.abr-.5)*.67;
        if(i.kind==40) {
            float wetCloth=saturate(rain*.83+.38*grime+.2*(1.-i.openness));
            float wash=1.-.28*smoothstep(.23,.75,fine.y*.47+.23*grit+.30*flake.z);
            c=lerp(i.color,c,.105)*lerp(tint,1.,.43)*(.812+.236*wash+.274*scrub);
            c*=lerp(float3(1.06,.894,.84),float3(.85,.91,1.03),grime);
            c=lerp(c,float3(.693,.523,.42),scrub*.119);
            c+=float3(.071,.064,.061)*splash*(.36+.69*crest);
            // Wax loses its sheen where flexing has lifted the fibres.
            // Broad stains are in bind space so the cut moves with the arm.
            float4 nap=grainAt(i.rest*float3(47,34,48));
            float chafe=saturate(.71*crest+.58*fracture+.39*grit-.45);
            float salt=smoothstep(.523,.81,.37*nap.b+.31*flake.g+.19*speck.z+.13*grit);
            float soakedIn=smoothstep(.31,.62,nap.r*.56+rubble.w*.18+.26*grime);
            c=lerp(c,float3(.736,.593,.468),.159*chafe+.16*salt*(.19+chafe));
            // Scuffed folds expose the light weft. The broad fields of wet
            // wax between them retain their dye, especially under the arms.
            float raised=smoothstep(.11,.78,crest);
            float abrasion=smoothstep(.487,.801,.38*speck.x+.34*nap.y+.28*rubble.b);
            float weft=abrasion*(.24+.76*raised);
            c=lerp(c,float3(.688,.502,.417),.197*weft);
            c*=float3(.947,.955,.972)*(1.017-.116*wetCloth-.097*soakedIn)*(1.-.34*bruised);
            // Rain follows compressed creases, leaving dull patches where
            // the nap has pulled free. Break the film at the thread scale.
            float4 bunch=grainAt(i.rest*float3(216.,244.,194.)+.76*nap.xyw);
            float welt=smoothstep(.54,.88,.64*bunch.g+.36*speck.w);
            float film=saturate(.15+.76*soakedIn+.41*furrow-.32*chafe-.36*welt);
            c*=1.+.181*(bunch.r-.46)+.206*(speck.x-.54)*grainWeight-.063*film;
            c+=float3(.06,.047,.039)*welt*scrub;
            // A fine diagonal twill lives below the wax. Let the fibres
            // disappear gradually as the camera leaves the weave.
            float3 thread=i.rest*float3(589.,473.,574.);
            float3 pitch=float3(thread.z+thread.y,thread.x+thread.z,thread.x+thread.y);
            pitch+=.12*(bunch.brg-.5);
            float3 coverage=1.-smoothstep(.209,.711,fwidth(pitch));
            float twill=dot(planes,coverage*sin(6.283185*pitch));
            c*=1.+.098*twill*(.61+.76*chafe);
            rough=clamp(.681-.216*wetCloth+.15*chafe+.098*(rubble.g-.41)
                        +.141*(fracture-.5)-.11*film+.124*welt+.063*twill,.297,.825);
            mat.normal=unitOr(lerp(n,mat.normal,.611)+(.172+.185*chafe)*grain+.087*(bunch.brg-.5),n);
            mat.metal=0;
        } else if(i.kind==41) {
            float silt=smoothstep(.46,.86,.45*fine.g+.23*grit+.32*speck.z);
            float worn=saturate(silt*.56+.37*splash+.21*furrow);
            c=i.color*float3(.986,1.016,1.045)*(.91+.11*grit+.089*speck.g);
            c=lerp(c,float3(.41,.29,.187),worn);
            c*=1.-.22*bruised;
            mat.normal=unitOr(n+.112*grain,n);
            mat.occlusion=1.;
            rough=.248+.30*worn+.131*grit;
            mat.metal=.024;
        } else if(i.kind==17) {
            float low=saturate(1.-abs(i.rest.y-.57)*2.23);
            c=lerp(i.color,c,.27)*tint*(.74+.61*scrub+.22*patch+.11*grime);
            c*=lerp(float3(1.,.97,1.05),float3(.86,.876,.854),grime);
            c+=float3(.196,.167,.124)*splash*(.4+.64*low+.23*crest);
            c*=1.-.45*bruised;
            mat.normal=unitOr(mat.normal+.195*grain,n);
            rough=.75+.158*(speck.b-.49)-.164*soaked;
        } else {
            float ink=saturate(1.-i.rest.y*4.82);
            float dust=saturate(grit*.31+grime*.46+splash*.53)*ink;
            c=lerp(c,i.color,.78)*(.568+.67*fracture+.26*grit);
            c+=float3(.21,.17,.119)*(dust+.53*scrub+.093*grain.x);
            mat.normal=unitOr(mat.normal+.182*grain,n);
            rough=.37+.34*grit+.16*scrub-.141*soaked;
        }
    } else if(i.kind==17 && item.animation.y!=.5 && item.animation.y!=.375 && item.animation.y!=.25) {
        float rib=bandNoise(plane*float2(9.5,37.5));
        float4 micro=grain4(plane*672.);
        c*=.57+.57*rib+.22*micro.x+.14*patch;
        mat.normal=normalize(mat.normal+.126*(fine.rgb-.5)+.107*(micro.rgb-.5));
        rough=.496+.23*micro.g+.107*rib-.139*soaked;
    }
    // Camera-dependent glints follow individual drops in bind space. Fade
    // sub-pixel beads into the material's microsurface instead of twinkling.
    float rainSpec=0;
    if(hunter && i.kind==24 && i.rest.y>1.532 && depth<4.) {
        // Anchor rain in metric head space. A cylindrical map carries a drop
        // continuously across a turning cheek instead of switching projections.
        float u=atan2(i.rest.x,-i.rest.z-.058)*.086;
        float y=i.rest.y-1.5;
        float2 st=float2(u,y);
        float2 footprint=fwidth(st);
        float2 cell=st*float2(141.,111.)+.39*grain4(st*58.+19.).xz;
        float4 seed=grain4(floor(cell)+float2(71.,119.));
        float2 r=frac(cell)-(.177+.646*seed.xy);
        float radius=.033+.143*seed.w*seed.w;
        float2 v=r/radius;
        v.y*=.441+.46*seed.y;
        // Slow runoff forms only at a few larger beads. The leading end is
        // round and heavy. The remaining film catches a narrower highlight.
        float2 course=st*float2(52.,16.);
        float4 flow=grain4(floor(course)+float2(4.,97.));
        float t=frac(f.eyeTime.w*(.074+.103*flow.y)+flow.x);
        float h=.837-.713*smoothstep(.107,.946,t);
        float lane=.245+.507*flow.z+.051*sin(221.*y+flow.y*17.)+.041*sin(344.*y+flow.z*12.);
        float2 q=(frac(course)-float2(lane,h))*float2(13.,18.);
        float moving=smoothstep(.33,.72,flow.w)*smoothstep(.0,.17,t)*(1.-smoothstep(.86,1.,t));
        float film=exp(-2.36*q.x*q.x)*smoothstep(-.4,.3,q.y)*
                   (1.-smoothstep(.72,.84,frac(course.y)))*moving;
        float bare=smoothstep(.007,.015,abs(y-.134))+smoothstep(.009,.018,abs(abs(i.rest.x)-.031));
        float fade=(1.-smoothstep(.00076,.00163,max(footprint.x,footprint.y)))*
                   saturate(bare)*smoothstep(.039,.061,y);
        float a=smoothstep(.27,.41,seed.z)*(.46+.32*seed.w);
        if(dot(q,q)<1.4 && moving>.26){v=q;v.x*=1.+.234*q.y;a=moving;}
        float d=dot(v,v);
        float rain=fade*a*(1.-smoothstep(.54,1.24,d));
        float smudge=fade*film*(.212+.736*grain4(st*125.).g)*smoothstep(.012,.046,abs(u));
        float3 tangent=unitOr(cross(mat.normal,float3(0,1,0)),float3(1,0,0));
        float3 vertical=normalize(cross(tangent,mat.normal));
        float3 bead=normalize(mat.normal+(.83*v.x)*tangent+(.74*v.y)*vertical);
        float3 halfV=normalize(view+float3(.36,.906,-.22));
        float breakLight=pow(saturate(dot(bead,halfV)),33.);
        float edge=smoothstep(.32,.98,d);
        float spark=exp(-8.2*dot(v-float2(-.26,.49),v-float2(-.26,.49)));
        // A patch of sky is refracted at the foot of each lens. Follow
        // the much narrower thread of water left above the moving bead.
        float foot=exp(-9.7*dot(v-float2(.145,-.52),v-float2(.145,-.52)));
        float caustic=exp(-10.*(q.x-.25)*(q.x-.25));
        rainSpec=rain*(.44*breakLight+.128*spark+.013*edge+.106*foot)+
                 (.037+.175*caustic)*smudge;
        mat.normal=normalize(lerp(mat.normal,bead,.558*rain)+.341*smudge*tangent);
        c*=1.-rain*(.091+.243*edge)-.21*smudge;
        rough=lerp(rough,.076,saturate(rain+.42*smudge));
    } else if(!hunter && depth<3.6 && (i.kind==54||i.kind==48||i.kind==49||i.kind==53||
                                      (item.animation.y==.25&&i.kind==6))){
        // Surface tension on the coating beads the film. Stretch the lower
        // half of each drop on a vertical face; leave the polished lip bare.
        float3 a=abs(normalize(i.restNormal));
        float2 uv=a.y>max(a.x,a.z)?i.rest.xz:a.x>a.z?i.rest.zy:i.rest.xy;
        float2 st=uv*float2(88.,78.);
        float pixel=max(length(ddx(st)),length(ddy(st)));
        float2 cell=st+.225*grain4(st*.81).bg;
        float4 seed=grain4(floor(cell)+float2(7.,37.));
        float2 v=frac(cell)-(.285+.43*seed.xy);
        v.y*=lerp(.57+.14*step(0.,v.y),1.,up);
        v/=max(.05,.053+.119*seed.w*seed.w);
        float d=dot(v,v);
        float amount=step(.493,seed.z)*smoothstep(item.animation.y==.25?.73:.923,.994,max(a.y,max(a.x,a.z)));
        amount*=(1.-smoothstep(.028,.183,pixel))*smoothstep(.03,.18,rain);
        float drop=(1.-smoothstep(.724,1.42,d))*amount;
        float3 right=a.y>max(a.x,a.z)||a.x<a.z?float3(1,0,0):float3(0,0,1);
        float3 above=a.y>max(a.x,a.z)?float3(0,0,1):float3(0,1,0);
        float3 bead=normalize(mat.normal+(right*v.x+above*v.y)*1.34);
        float glint=pow(saturate(dot(bead,normalize(view+float3(.24,.96,-.125)))),34.);
        rainSpec=drop*(.174*glint+.032*smoothstep(.34,1.,-v.y));
        mat.normal=normalize(lerp(mat.normal,bead,drop*.72));
        rough=lerp(rough,.106,drop);
        c*=1.-drop*(.143+.263*saturate(d));
    } else if(hunter && depth<5. &&
       (i.kind==24||i.kind==29||i.kind==30||i.kind==31||i.kind==40||i.kind==41||
        (item.animation.y==1&&i.kind==17&&i.rest.y>1.044))) {
        float3 face=abs(normalize(i.restNormal));
        float2 uv=face.y>max(face.x,face.z)?i.rest.xz:face.x>face.z?i.rest.zy:i.rest.xy;
        float2 patchUV=uv*(i.kind==24?141.:73.);
        float pixelSize=max(length(ddx(patchUV)),length(ddy(patchUV)));
        float4 k=grain4(floor(patchUV)+14.);
        float2 beadOffset=frac(patchUV)-(.23+.54*k.xy);
        beadOffset.y*=.58+.42*k.z;
        float size=(.043+.132*k.w)*(i.kind==24?.64:1.);
        float2 v=beadOffset/size;
        float d=dot(v,v);
        float drop=(1.-smoothstep(.48,1.12,d))*(1.-smoothstep(.09,.50,pixelSize));
        drop*=step(i.kind==24?.58:.37,k.b)*(.19+.59*k.w);
        float3 tangent=unitOr(cross(float3(0,1,0),mat.normal),float3(1,0,0));
        float3 bitangent=cross(mat.normal,tangent);
        float3 waterN=normalize(mat.normal+(tangent*v.x+bitangent*v.y)*.87);
        float glint=saturate(dot(waterN,normalize(view+float3(.24,.96,-.125))));
        rainSpec=drop*(.014+.517*pow(glint,41.)+.055*smoothstep(.4,1.,v.y));
        if(item.animation.y==1&&(i.kind==40||i.kind==17)) {
            // The wet webbing sheds drops at its edges. A dark contact
            // rim, a cloud reflection and a second pin of light at the base
            // are visible only while a bead covers several image pixels.
            float area=1.-smoothstep(.061,.143,pixelSize);
            float exposed=saturate(.41+.84*n.y+.22*flake.w);
            float wet=area*exposed*drop;
            float2 edge=v-float2(-.23,.51);
            float2 foot=v-float2(.213,-.542);
            float fleckPoint=exp(-10.1*dot(edge,edge));
            float returnLight=exp(-12.4*dot(foot,foot));
            rainSpec+=wet*(.37*fleckPoint+.184*returnLight+.099*pow(saturate(1.-abs(d-.806)),9.));
            c*=1.-.37*wet*smoothstep(.172,.97,d);
        }
        mat.normal=normalize(lerp(mat.normal,waterN,drop));
        c*=1.-drop*.177;
        rough=lerp(rough,.096,drop);
    }
    float3 N=mat.normal;
    float3 L=f.sun.xyz;
    float3 H=normalize(L+view);
    float nv=max(.05,saturate(dot(N,view)));
    float nl=saturate(dot(N,L));
    float nh=saturate(dot(N,H));
    float vh=saturate(dot(view,H));
    float3 R=reflect(-view,N);
    float3 base=toLinear(c);
    float metal=mat.metal;
    float3 F0=lerp(float3(.036,.036,.036),base,metal);
    float3 F=F0+(1-F0)*pow(1-vh,5);
    float a2=max(.006,rough*rough*rough*rough);
    float d=nh*nh*(a2-1)+1;
    float D=a2/(3.14159*d*d);
    float k=(rough+1)*(rough+1)*.125;
    float G=(nv/(nv*(1-k)+k))*(nl/(nl*(1-k)+k));
    float3 ggx=D*G*F/max(.001,4*nl*nv);
    float3 environment=lerp(float3(.092,.118,.127),float3(.56,.66,.725),saturate(N.y*.54+.46));
    float4 incoming=incomingSky(p,n);
    // Bent light follows the largest visible opening. Slab undersides
    // receive a diffuse return from the apron, tinted by the rising tide.
    float side=dot((incoming.yz-.5)*(2./3.),N.xz);
    float skyAccess=saturate(incoming.x+1.28*side);
    float occluded=min(1.,.184+.902*skyAccess);
    float flood=smoothstep(-.065,.54,f.screen.z);
    float below=1.-smoothstep(2.99,3.57,p.y);
    float returnLight=(.062+.53*incoming.w)*saturate(.46-.65*N.y);
    float enclosure=below*saturate(1.38-1.49*incoming.x);
    float3 reflected=lerp(float3(.422,.416,.367),float3(.281,.706,.729),flood);
    float3 bounce=reflected*returnLight*enclosure;
    float3 sunLight=light*lerp(.243,.12,dark)*shadow*nl;
    float3 skyColor=lerp(float3(.054,.073,.079),radiance(R),smoothstep(-.14,.32,R.y));
    float fr=pow(1.-nv,4);
    float3 indirectSpec=skyColor*(F0+(1-F0)*fr)*(1-.82*rough)*(.42+.58*soaked);
    float3 linearLight=base*(1.-metal*.64)*(environment*occluded+bounce+sunLight)
                     +indirectSpec*occluded+ggx*sunLight+bounce*F0*(1.-.64*rough);
    if(!hunter&&item.animation.y==.25&&i.kind!=23) {
        // A film of rain connects the irregular hide to the smoother cowl.
        // The narrow lobe moves across the shell as the animal turns.
        bool hood=i.kind==6 && i.rest.z<-1.;
        float gloss=smoothstep(.11,.62,1.-rough);
        float3 opening=normalize(float3(-.42,.726,-.38));
        float highlight=pow(saturate(dot(R,opening)),hood?31.:19.);
        float window=pow(saturate(1.-abs(R.y-.552)),5.4);
        float skyStrip=smoothstep(.18,.89,R.y)*(.166+.49*window);
        float coat=hood?.241:i.kind==6?.123:i.kind==17?.042:.077;
        float film=(.17+.83*gloss)*(.62+.38*soaked);
        float lightCatch=coat*film*(skyStrip+highlight+.44*fr);
        linearLight+=occluded*(lightCatch+1.3*rainSpec)*float3(.836,.9,.998);
        if(hood) {
            float3 delta=(i.rest-float3(0.,.652,-1.468))*float3(74.,35.,52.);
            linearLight+=float3(.322,.071,.009)*exp(-dot(delta,delta));
        }
    }
    if(!hunter&&item.animation.y==.375&&i.kind==17) {
        float3 axis=mul((float3x3)item.model,normalize(float3(.18*i.rest.x,-.7,.88)));
        float3 hair=unitOr(axis-N*dot(axis,N),axis);
        float grazing=pow(saturate(1.-nv),2.72);
        float broad=pow(saturate(1.-abs(dot(hair,H))),4.36);
        float glint=(.26+.74*broad)*(.008+.058*grazing)*(.3+.7*soaked);
        float gap=pow(saturate(dot(R,normalize(float3(-.275,.82,-.457)))),10.);
        glint+=gap*.034*soaked;
        linearLight=linearLight*float3(1.10,1.015,.929)+glint*occluded*float3(.813,.87,.944);
    }
    if(!hunter&&item.animation.y==.375&&(i.kind==6||i.kind==22)&&i.rest.z<-1.) {
        // Wet corners of the muzzle and the worn upper rim of the socket
        // catch a broken reflection under the brow.
        float shine=pow(saturate(dot(R,normalize(float3(.216,.844,-.418)))),14.);
        float strip=pow(saturate(1.-abs(R.y-.517)),7.6);
        float coat=i.kind==6?.12:.064;
        linearLight+=float3(.721,.82,.93)*occluded*coat*(.25*strip+shine+.24*fr);
    }
    if(!hunter && (i.kind==4||i.kind==42||i.kind==43) && depth<39.) {
        // Water breaks the reflected cloud into islands between wet facets.
        float ledge=saturate(.29+.72*N.y);
        float lit=smoothstep(.05,.531,R.y)*(1.-smoothstep(.75,.987,R.y));
        float glisten=saturate((.57-rough)*2.44);
        float fade=occluded*(1.-smoothstep(22.,39.,depth));
        linearLight+=fade*(base*float3(.142,.192,.208)+
                skyColor*(.069+.164*fr)*lit*glisten*(.46+.68*ledge));
        float wetland=f.field.w*smoothstep(39.,64.,length(p.xz));
        float sunFlash=pow(saturate(dot(f.sun.xyz,R)),98.);
        float rainLight=pow(saturate(dot(R,normalize(float3(.315,.91,-.418)))),13.);
        linearLight+=wetland*fade*(.318*sunFlash*float3(1.,.815,.524)+rainLight*float3(.073,.097,.112))*
                    (.289+.718*glisten)*(.417+.576*ledge);
    }
    if(!hunter && i.kind==60) {
        float fresnel=pow(saturate(1.-nv),2.24);
        float glint=pow(saturate(dot(R,normalize(float3(.22,.73,.38)))),13.);
        float3 rim=lerp(float3(.141,.251,.273),float3(.488,.341,.203),large);
        linearLight+=rim*(.037+.587*glint+.089*fresnel)*(.094+.906*skyAccess);
        // Light through the open shaft grazes the wet folds. A diffuse
        // return off the pool reaches the inside of the vaulted ceiling.
        if(p.x<-45.) {
            float3 mouth=float3(-50.26,7.59,6.05);
            float3 delta=mouth-p;
            float d2=dot(delta,delta);
            float3 opening=delta*rsqrt(.061+d2);
            float facing=saturate(.3+.82*dot(N,opening));
            float sheen=pow(saturate(dot(R,opening)),3.6);
            float3 sky=float3(.661,.824,.946);
            float shaft=smoothstep(7.13,9.13,p.y)*smoothstep(47.83,50.91,-p.x);
            float scale=4.1/(2.14+d2);
            float caustic=1.-smoothstep(.017,.154,abs(.526-noise(p.xz*2.5+p.y*.42+f.eyeTime.w*.32)));
            float glistening=smoothstep(.41,.751,.66*fine.r+.34*flake.b);
            float bright=pow(saturate(dot(R,opening)),14.);
            linearLight*=lerp(.908,.293,smoothstep(6.8,10.2,p.y)*(1.-shaft));
            linearLight+=sky*(shaft*(base+.061)*1.62+scale*(base*facing+.121*sheen+.581*bright*glistening));
            linearLight+=float3(.239,.573,.66)*(.091+.031*caustic)*(base+.081)*saturate(.56-.44*N.y);
        }
    }
    // A flood lights the soffit from below. Project two moving ripple
    // fields onto the sheltered surfaces, weakening away from the water.
    [branch] if(!mirror && flood>0. && enclosure>.15 && p.y>f.screen.z &&
                  max(abs(p.x-7.52)*1.44,abs(p.z+2.))<4.51) {
        float altitude=p.y-f.screen.z;
        float time=.54*f.eyeTime.w;
        float2 q=p.xz+altitude*float2(.49,-.33);
        float2 bend=grain4(q*2.4+time*.21).rg;
        float wave=noise(q*float2(2.36,1.72)+bend*.7+float2(time,-.57*time));
        float waveB=noise(q*float2(3.36,2.73)+bend.yx*.62+float2(-.82*time,.39*time));
        float kink=abs(wave*.55+waveB*.45-.519);
        float arc=1.-smoothstep(.004,.086+.028*altitude,kink);
        float fade=(1.-smoothstep(3.62,4.51,max(abs(p.x-7.52)*1.44,abs(p.z+2.))));
        float reflectedSky=fade*flood*enclosure*saturate(.51-.49*N.y)*(.245+.755*arc*arc);
        linearLight+=(base+.072)*float3(.062,.319,.353)*reflectedSky;
    }
    if(!hunter && (i.kind==35||i.kind==36)) {
        float wetEdge=pow(saturate(1.-abs(R.y-.38)),6.);
        float entry=smoothstep(-40.6,-37.2,p.x);
        float pool=.23+.61*smoothstep(.21,.78,patch*.74+.26*flake.r);
        float wet=saturate(.613-rough)*(.31+.69*entry)*(.48+.52*pool);
        linearLight+=skyColor*wet*(.17+.65*fr+.52*wetEdge)*(.131+.869*shadow);
        if(i.kind==36)linearLight+=base*float3(.25,.28,.189)*saturate(-dot(N,L));
    }
    if(!hunter && i.kind==51) {
        float ridge=pow(saturate(1.-abs(R.y-.32)),27.);
        float3 reflection=skyColor*(.029+.372*fr)*smoothstep(.127,.64,R.y);
        float rim=pow(saturate(dot(N,normalize(view+float3(.16,.872,-.481)))),57.);
        float drop=pow(saturate(dot(N,normalize(view+float3(-.283,.513,.767)))),191.);
        float3 gleam=float3(.784,.867,.946)*(.286*ridge+.126*rim+.317*drop);
        linearLight=linearLight*.75+(reflection+gleam)*(.34+.66*occluded)*(.26+.74*up);
    }
    if(!hunter && (i.kind==0||i.kind==48||i.kind==49||i.kind==53||i.kind==54)) {
        // The top of wet steel picks up a strip of pale sky. The flatter
        // the reflected angle, the more of the horizon reaches the eye.
        float gleam=pow(saturate(1.-abs(R.y-.34)),8.4);
        float damp=saturate(.54+soaked-.76*rough);
        float exposed=smoothstep(.02,.42,R.y)*(.29+.71*gleam);
        float coat=i.kind==0?.067:i.kind==54?.087:i.kind==53?.104:.172;
        linearLight+=occluded*(damp*(exposed+fr*.6)*coat+rainSpec)*float3(.693,.818,.95);
    }
    if(hunter) {
        // Broad, overcast backlight along wet silhouettes. Softer on fabric
        // than polished nacre. Use the environment in every camera.
        float reflectance=i.kind==29?.251:i.kind==31||i.kind==30?.184:i.kind==24?.083:.113;
        float skyExposure=pow(saturate(dot(N,normalize(float3(.79,.48,-.32)))),3.);
        linearLight+=reflectance*float3(.66,.77,.88)*(.32*skyExposure+.64*fr)*occluded;
        if(i.kind==6&&item.animation.y==1) {
            float catchLight=.14+.47*smoothstep(-.13,.47,R.y)+.25*fr;
            linearLight+=base*float3(.86,.911,1.)*catchLight*sqrt(occluded);
        }
        if(i.kind==41)linearLight+=base*float3(.127,.129,.13)*occluded;
        if(i.kind==29)linearLight+=base*(.026+.105*up)*occluded;
        if(i.kind==30&&i.uv.x>.024) {
            // Treat each bay as a backlit sheet. The thicker cartilage at
            // either boundary and the inner folds transmit much less light.
            float ray=(i.uv.x-.04)*14./.94;
            float web=smoothstep(.029,.31,abs(frac(ray+.506)-.5));
            float mass=saturate(.32+.81*web+.36*(flake.y-.5));
            float distal=smoothstep(.382,.986,i.uv.y);
            float copper=smoothstep(.718,1.,i.uv.y+.183*(flake.x-.5));
            float thin=distal*mass;
            float4 tissue=grain4(float2(ray*5.17,i.uv.y*18.3)+.218*flake.xy);
            // Transparent-looking pockets between the opaque ribs take
            // their hue from the changing sky and the thinner amber tips.
            float warm=smoothstep(.67,.97,i.uv.y+.131*(tissue.g-.5));
            float clear=web*smoothstep(.29,.845,tissue.r*.56+flake.g*.44)*distal;
            float filament=pow(saturate(.5+.5*cos((ray+.018*tissue.a)*6.283185*6.)),6.);
            float through=saturate(.54-.46*N.y);
            float back=saturate(.24-.76*dot(N,f.sun.xyz));
            float irradiance=(.33+.39*through+.28*back)*(.29+.71*occluded);
            float3 tint=lerp(float3(.047,.119,.139),float3(.269,.084,.046),copper);
            float3 transmitted=lerp(float3(.071,.203,.229),float3(.537,.211,.074),warm);
            linearLight+=transmitted*(clear+.17*filament*web)*irradiance*(.34+.66*thin);
            linearLight+=float3(.617,.327,.142)*pow(i.uv.y,4.)*saturate(-N.y)*clear;
            linearLight+=thin*tint*irradiance*(.43+.57*i.openness);
            float pale=pow(saturate(1.-abs(R.y-.61)),11.);
            float glint=pow(1.-nv,3.)+.59*pale;
            linearLight+=float3(.164,.191,.206)*glint*occluded*(.32+.68*web);
            float waterRim=pow(saturate(1.-abs(R.y-.63)),17.);
            float reflection=waterRim*(.55+.45*R.x)*(.24+.63*web)*(.51+.49*up);
            linearLight+=float3(.48,.494,.464)*reflection*occluded;
            linearLight+=float3(.069,.021,.013)*pow(i.uv.y,6.)*(.29+.71*web);
        }
        float3 skylight=normalize(float3(.65,.70,.40));
        float keyLight=saturate(dot(N,skylight));
        float3 window=normalize(view+skylight);
        float nhKey=saturate(dot(N,window));
        // Softbox approximation to the broad break in the cloud layer.
        float rimLight=pow(nhKey,lerp(94.,9.,rough));
        float fabric=i.kind==40?.56:1.;
        float response=i.kind==24?.105:i.kind==27?.32:i.kind==26?.064:
                       i.kind==29?.31:i.kind==30||i.kind==31?.173:i.kind==40?.068:.061;
        linearLight*=lerp(.70,1.17,keyLight);
        linearLight+=float3(.84,.903,1.)*occluded*(response*rimLight*fabric*(1.-.42*rough)+rainSpec);
        if(item.animation.y==1 && (i.kind==40||i.kind==41||i.kind==17||i.kind==22)) {
            float keyWrap=saturate(dot(N,normalize(float3(.74,.6,.27))));
            float env=saturate(.14+.63*keyWrap+.37*up);
            float grazing=pow(1.-nv,3.)*smoothstep(-.42,.87,N.y);
            float fiber=i.kind==40?.032:i.kind==17?.054:.032;
            linearLight=linearLight*(.78+.51*env)+base*float3(.258,.219,.182)*env*occluded;
            linearLight+=float3(.86,.802,.734)*fiber*grazing*occluded;
        }
        if(item.animation.y==2 && (i.kind==29 || i.kind==30 || i.kind==31 || i.kind==17)) {
            // A broad cloud reflection with a bright broken edge. Most of the
            // water film catches the sky, the woven sling remains diffuse.
            float3 opening=normalize(float3(.488,.813,.227));
            float3 halfway=normalize(opening+view);
            float lobe=saturate(dot(halfway,N));
            float specularLobe=pow(lobe,lerp(281.,33.,rough));
            float sheen=pow(lobe,lerp(22.,9.,rough));
            float layer=i.kind==29?.814:i.kind==31?.558:i.kind==17?.035:.683;
            float gleam=smoothstep(.44,.61,R.y)*smoothstep(-.42,.74,R.x);
            float broad=saturate(N.y*.54+.46);
            float shadowing=.129+.871*i.openness*i.openness;
            linearLight+=float3(1.,.914,.812)*(.438*specularLobe+.043*sheen+.024*gleam)*occluded*layer*shadowing;
            linearLight+=base*float3(.37,.31,.276)*broad*occluded*shadowing;
            if(i.kind==31) {
                // A broad, broken reflection of the sky over wet cuticle.
                float edge=smoothstep(.198,.611,R.y)*(1.-smoothstep(.59,.953,R.y));
                float flood=max(smoothstep(.27,.357,abs(i.rest.x)),1.-smoothstep(.117,.25,i.rest.y));
                float lightBand=pow(saturate(1.-abs(R.y-.42)),19.);
                float coat=smoothstep(.64,.85,1.-rough)*flood*(1.-smoothstep(.61,.82,i.rest.y));
                linearLight+=float3(.731,.857,.914)*coat*(.019*edge+.049*lightBand)*occluded*shadowing;
            }
            if(i.kind==29) {
                float horizon=smoothstep(.014,.39,R.y)*(1.-smoothstep(.59,.823,R.y));
                float rim=.006+.068*horizon+.079*pow(saturate(1.-nv),3.);
                linearLight+=float3(.88,.962,1.02)*rim*occluded*shadowing;
                float crown=smoothstep(1.641,1.759,i.rest.y)*(1.-smoothstep(.02,.042,abs(i.rest.x)));
                linearLight*=1.-.686*crown;
                float skull=smoothstep(1.562,1.692,i.rest.y)*(1.-smoothstep(.123,.144,abs(i.rest.x)));
                float3 film=normalize(lerp(N,n,.39));
                float3 ray=reflect(-view,film);
                float skyBreak=pow(saturate(1.-abs(ray.y-.667)),13.);
                float over=pow(saturate(dot(film,normalize(view+float3(.042,.961,-.421)))),77.);
                float4 pock=grainAt(i.rest*float3(244.,319.,287.));
                float shellGlint=(.236*skyBreak+.307*over)*shadowing*(.184+.816*skull);
                // An unbroken water film reflects a thin edge of the cloud
                // bank. Use the rest position so its patchiness moves with
                // the shell and keep it broad once the film is unresolved.
                float seam=ray.y-.61+.071*ray.x-.083*ray.z;
                float blur=min(.16,.65*fwidth(seam));
                float extent=.027+blur;
                float slit=.027/extent*exp(-seam*seam/(extent*extent));
                float varnish=smoothstep(.18,.79,.71*pock.r+.29*flake.w);
                float gloss=(.46+.52*varnish)*(.053+.96*skull)*shadowing;
                shellGlint+=gloss*(1.02*slit+.62*pow(saturate(dot(ray,opening)),146.));
                linearLight+=float3(.927,.944,1.018)*shellGlint*occluded*(.627+.751*pock.g);
            }
        }
        if(i.kind==27||i.kind==26) {
            float sheen=smoothstep(.24,.48,R.y)*(1.-smoothstep(.76,.96,R.y));
            linearLight+=float3(.072,.096,.128)*sheen*(.51+.49*R.x);
        }
    }
    if(hunter && i.kind==24) {
        float wrap=saturate((dot(N,L)+.46)/1.46);
        linearLight+=base*float3(.084,.041,.029)*saturate(1.-nl);
        linearLight+=base*float3(.139,.106,.072)*wrap*occluded;
        // Broad grazing lobe from wet skin, concentrated along the ridge
        // of the nose, cheekbones and forehead. Protect the lower eyelid.
        float3 over=normalize(float3(.395,.89,-.224));
        float lobe=pow(saturate(dot(N,normalize(over+view))),42.);
        linearLight+=float3(.078,.071,.068)*lobe*occluded*saturate(1.-rough);
        float broad=saturate(.49+.51*normalize(.73*n+.27*N).y);
        float3 scatter=base*float3(.161,.093,.047)*(.24+.72*broad)*occluded;
        float3 shaft=normalize(float3(.48,.512,.85));
        float key=saturate(.11+.89*dot(N,shaft));
        float sheen=pow(saturate(dot(N,normalize(shaft+view))),34.);
        linearLight=linearLight*lerp(.703,1.062,smoothstep(-.21,.86,N.y))+scatter;
        linearLight=linearLight*(.693+.484*key)+occluded*(base*float3(.172,.149,.115)*key+
                    float3(.049,.046,.041)*sheen*key);
        // A soft cool sky reflection follows the plane of each cheek and
        // the eyebrow arch. The nose casts local shade onto the far cheek.
        float3 port=normalize(float3(.342,.728,-.541));
        float bounce=saturate(dot(N,port));
        float wetness=pow(saturate(dot(N,normalize(view+port))),lerp(84.,24.,rough));
        float3 wrapLight=float3(.91,.931,1.)*bounce;
        float flesh=1.-smoothstep(1.51,1.532,i.rest.y);
        float lips=exp(-pow(i.rest.x*50.,2.)-pow((i.rest.y-1.562)*162.,2.));
        linearLight+=wrapLight*(base*.139+(.044-.021*lips)*wetness)*occluded;
        float socketRim=exp(-pow((abs(i.rest.x)-.031)*46.,2.)-pow((i.rest.y-1.639)*151.,2.));
        float eyelid=exp(-pow((abs(i.rest.x)-.032)*63.,2.)-pow((i.rest.y-1.634)*175.,2.));
        linearLight=lerp(linearLight,base*float3(.52,.435,.39),.339*socketRim);
        linearLight+=base*float3(.091,.069,.056)*eyelid*(.57+.94*eyeClosure());
        float preseptal=1.-smoothstep(.012,.024,abs(abs(i.rest.x)-.032));
        float4 rim=eyeRim(i.rest.x);
        float foldLine=exp(-pow((i.rest.y-rim.y-.00248*rim.z)*1202.,2.));
        float shineLine=exp(-pow((i.rest.y-rim.y-.00117*rim.z)*1164.,2.));
        float plate=preseptal*rim.z*(1.-eyeClosure());
        float edge=exp(-pow((i.rest.y-rim.y-.00144*rim.z)*712.,2.));
        float lowerEdge=i.rest.y-rim.x;
        float lidRoll=exp(-pow((lowerEdge+.00142)*641.,2.));
        float wetLine=exp(-pow((lowerEdge+.00021)*2220.,2.));
        float crease=exp(-pow((lowerEdge+.0032)*581.,2.));
        linearLight+=plate*(.241*base*lidRoll+float3(.086,.067,.058)*wetLine*occluded);
        linearLight*=1.-plate*(.482*foldLine+.294*crease);
        linearLight+=(base*float3(.312,.248,.174)*shineLine+float3(.026,.022,.021)*edge)*plate*occluded;
        linearLight*=1.-.111*flesh;
        // The water line darkens into the recess at the corners. Mask the
        // specular contribution here too. A wet return isn't open to the sky.
        float mouthX=abs(i.rest.x-.00052);
        float above=i.rest.y-(1.56924+.00103*sin(3.715*mouthX/.0252)+.00049*tanh(i.rest.x*91.));
        float inFront=1.-smoothstep(-.145,-.122,i.rest.z);
        float ends=exp(-pow((mouthX-.0224)*202.,2.)-pow(above*318.,2.));
        float gap=exp(-pow(above*839.,2.))*(1.-smoothstep(.012,.025,mouthX));
        float pocket=saturate(.613*ends+.49*gap)*inFront;
        linearLight=lerp(linearLight,base*float3(.192,.064,.048),pocket);
        // Lip sheen is narrow and broken where adjacent ridges vary.
        float lowerLip=exp(-pow((above+.004)*427.,2.)-pow(mouthX*61.,2.));
        float wetRidge=grain4(i.rest.xy*float2(1166.,349.)).z;
        float film=lerp(.26,1.,smoothstep(.16,.86,wetRidge));
        float glancing=pow(saturate(dot(N,normalize(view+float3(.22,.66,.07)))),21.);
        float upperLip=exp(-pow((above-.0031)*239.,2.)-pow(mouthX*48.,2.))*inFront;
        linearLight=lerp(linearLight,base*float3(.364,.251,.208),.69*upperLip);
        linearLight+=float3(.012,.011,.009)*lowerLip*inFront*(.38+glancing)*film*occluded;
        // At grazing angles sky light follows the roll of the lower lip.
        // Keep a smooth warm transition from the upper lip to the philtrum.
        float soften=saturate(upperLip+.81*lowerLip*inFront)*(1.-gap);
        linearLight=lerp(linearLight,base*(.47+.177*key+.16*broad),.27*soften);
        // Two shallow creases roll back towards the temple. The edge
        // facing the sky is lighter on the upper fold and on the tear line.
        float sx=abs(i.rest.x);
        float t=(sx-.03)/.018;
        float y=i.rest.y-1.6244-.00493*t*t-.00061*t;
        float orbital=exp(-pow(t*.79,4.))*inFront;
        float groove=exp(-pow((y+.00082)*1516.,2.))+.42*exp(-pow((y+.0029)*1749.,2.));
        linearLight*=1.+orbital*(.193*exp(-pow(y*894.,2.))-.263*groove);
        // Light scatters through the ball of the cheek. Pigmentation varies
        // in coarser clusters than the microsurface response.
        float cheek=exp(-pow((sx-.042)*45.,2.)-pow((i.rest.y-1.613)*81.,2.));
        float nose=exp(-pow(sx*66.,2.)-pow((i.rest.y-1.609)*64.,2.));
        float face=inFront*(1.-smoothstep(.064,.079,sx));
        float strain=saturate(.38-.42*min(0.,f.kestrel.w)+.52*f.kestrel.z+.45*eyeClosure());
        float browY=i.rest.y-1.651;
        float furrow=sx-.00674-.23*browY-.00068*sign(i.rest.x)-.00049*sin(398.*browY);
        float pinch=exp(-pow(browY*87.,2.))*strain*face;
        // Only a narrow fold sits in shade. Its far bank reflects sky.
        float trough=exp(-pow(furrow*1027.,2.));
        float bank=exp(-pow((furrow-.00158)*712.,2.));
        linearLight*=1.+pinch*(.227*bank-.424*trough);

        // The crease runs from the alar wing around the corner of the
        // mouth. Its near slope catches the sky when the cheek rises.
        float cheekY=1.594-i.rest.y;
        float foldX=sx-.0161-.625*cheekY+7.35*cheekY*cheekY-.00058*sign(i.rest.x);
        float turn=exp(-pow((cheekY-.012)*70.,2.))*face*(.66+.48*strain);
        float shadowLine=exp(-pow(foldX*592.,2.));
        float roll=exp(-pow((foldX-.00203)*463.,2.));
        linearLight*=1.+turn*(.132*roll-.264*shadowLine);
        float4 freckles=grainAt(i.rest*346.);
        float4 small=grainAt(i.rest*673.+.45*freckles.bga);
        float freckle=smoothstep(.524,.695,freckles.g*.621+.379*small.r);
        float scatterArea=face*(1.02*cheek+.536*nose)*smoothstep(.241,.518,freckles.b);
        float2 patch=(i.rest.xy+float2(.028,.022)*i.rest.z)*178.;
        float4 seed=grain4(floor(patch)+float2(189,43));
        float2 center=frac(patch)-lerp(.24,.76,seed.xy);
        float r=length(center*float2(1.03+.24*seed.y,1.06));
        float feather=clamp(fwidth(r),.041,.441);
        float stain=1.-smoothstep(.05+.088*seed.z-feather,.072+.088*seed.z+feather,r);
        float dotMask=face*saturate(1.09*cheek+.72*nose)*smoothstep(.28,.63,seed.w);
        linearLight*=1.-float3(.49,.576,.649)*freckle*scatterArea;
        linearLight*=1.-float3(.536,.636,.637)*stain*dotMask*saturate(.068/feather);
        linearLight*=.992+.177*(small.g-.44)*face;
        // The exposed ridge is cooler than the planes turning away
        // from the opening in the clouds. Preserve local pigment there.
        float rose=face*saturate(.36+.76*cheek+.47*nose)*(1.-.55*broad);
        linearLight*=1.+float3(.04,-.063,-.057)*rose;

        linearLight+=float3(.15,.095,.058)*pow(1.-nv,3.7)*smoothstep(-.38,.6,dot(N,L))*occluded;
        // The broad planes turning towards the cloud cover scatter warm
        // light. Leave a cool, more concentrated reflection on their rim.
        float relief=face*(.42*cheek+.32*nose+.69*socketRim+.28*orbital);
        linearLight+=base*float3(.102,.087,.075)*relief*lerp(.63,1.,occluded);
        float raking=pow(saturate(dot(n,normalize(float3(-.62,.55,.56)+view))),42.);
        linearLight+=float3(.041,.042,.045)*raking*relief*occluded;
        if(f.field.x>.5) {
            // The cropped groom has separate whiskers. Continue the clipped
            // roots into the skin where the individual hairs become subpixel.
            float ry=i.rest.y;
            float4 seedR=grainAt(i.rest*float3(1152.,915.,1253.));
            float split=smoothstep(.001,.008,sx);
            float chin=1.-smoothstep(1.542,1.566,ry+.012*split);
            float bar=1.5802-.005*pow(sx/.023,2.)+.0011*seedR.z;
            float brush=exp(-pow((ry-bar)*249.,2.))*(1.-smoothstep(.016,.028,sx));
            float jawLine=1.543+.013*split+.059*smoothstep(.015,.085,sx);
            float jaw=1.-smoothstep(-.004,.016,ry-jawLine+.004*small.x);
            float whiskers=max(chin,jaw)*.618+brush*(.61+.53*split);
            float margin=smoothstep(1.487,1.532,ry)*(1.-smoothstep(-.092,-.023,i.rest.z));
            float salt=smoothstep(.723,.947,seedR.g)*.38;
            float cover=saturate(whiskers*margin*(.46+.55*seedR.x+.34*freckles.b));
            linearLight=lerp(linearLight,linearLight*float3(.174,.223,.265)+(.001+.013*salt)*occluded,cover);
            float track=ry-1.644-.0036*sin(79.*sx-1.22);
            float heavy=exp(-pow(track*247.,2.))*smoothstep(.008,.018,sx)*(1.-smoothstep(.036,.057,sx));
            float wrinkle=ry-1.671-.0026*sin(sx*121.)+.00074*small.r;
            float weather=exp(-pow(940.*wrinkle,2.))+.7*exp(-pow(837.*(wrinkle-.006),2.));
            float squint=exp(-pow((sx-.053)*96.,2.))*(.5+.5*sin((ry-.21*sx)*1584.))*exp(-pow((ry-1.63)*92.,2.));
            // The lower eyelid and the weathered jaw receive light from
            // below the brow. Keep that fill in the skin, out of the hair.
            float under=smoothstep(1.515,1.543,ry)*(1.-smoothstep(1.613,1.671,ry));
            float shade=(1.-smoothstep(-.11,-.04,i.rest.z))*(1.-.86*cover);
            float stubbleLight=.106*under+.091*orbital+.044*cheek;
            float3 bounceLight=base*float3(.756,.831,.864)*(.317+.683*occluded);
            linearLight+=bounceLight*stubbleLight*shade;
            linearLight*=1.-face*(heavy*.426+.236*squint+.226*weather+.101*orbital);
            linearLight*=float3(1.022,1.093,1.071);
        }
    }
    if(hunter && f.field.y>.5 && item.animation.y==2) {
        // Windswept fans show a thin rust film at the edge. Speckling
        // breaks up the flanks while the facial ridge stays almost black.
        float4 patina=grainAt(i.rest*float3(26.,37.,29.));
        if(i.kind==30) {
            float rim=smoothstep(.114,.391,abs(i.rest.x));
            float foil=saturate(.73*rim+.32*patina.b);
            linearLight*=lerp(float3(.57,.48,.341),float3(1.42,.936,.692),foil);
            linearLight+=float3(.226,.069,.041)*foil*foil*(.28+.77*patina.z)*occluded;
        } else if(i.kind==29) {
            float scale=smoothstep(.351,.568,i.color.r)*(1.-smoothstep(1.463,1.575,i.rest.y));
            float3 shell=lerp(float3(.658,.604,.45),float3(1.21,1.04,.93),scale);
            linearLight*=shell*(.775+.38*patina.w);
        } else if(i.kind==31) {
            float4 scales=grainAt(i.rest*float3(128.,93.,143.)+.36*patina.agr);
            float lichen=smoothstep(.31,.764,.72*patina.x+.28*scales.z);
            float bands=i.rest.y*21.+abs(i.rest.x)*19.+.79*patina.g;
            float bars=smoothstep(.46,1.08,sin(bands)+.56*(scales.x-.56));
            float lip=smoothstep(.69,.856,.54*scales.y+.46*patina.x);
            float3 moss=lerp(float3(.562,.536,.486),float3(1.39,1.19,.84),lichen);
            moss*=1.-.351*bars;
            // A pale broken stripe along the folded skin under the shell.
            float breast=(1.-smoothstep(.038,.177,abs(i.rest.x)))*smoothstep(.927,1.086,i.rest.y);
            float belly=breast*(1.-smoothstep(-.086,.013,i.rest.z));
            float throat=smoothstep(1.38,1.497,i.rest.y)*(1.-smoothstep(1.59,1.718,i.rest.y));
            throat*=belly*(1.-smoothstep(.038,.079,abs(i.rest.x)));
            float3 ventral=float3(2.17,1.82,1.16)*(.61+.84*patina.z);
            linearLight*=lerp(moss,ventral,belly);
            linearLight+=float3(.036,.026,.011)*occluded*lip;
            linearLight=lerp(linearLight,linearLight*float3(1.59,.75,.62)+
                              float3(.112,.023,.007)*(.41+scales.x)*occluded,throat);
        }
    }
    if(hunter && item.animation.y==2 && i.kind==27) {
        float2 d=i.uv*2.-1.;
        float radius=length(d);
        float aperture=1.-smoothstep(.73,1.,radius);
        // A broken opening in the clouds moves over the curved lens.
        // The two eyes see it at different angles, including in mirrors.
        float horizon=R.y-.664-.14*R.x+.102*R.z;
        float cloud=smoothstep(.19,.42,R.y)*(1.-smoothstep(.695,.785,R.y));
        float bar=exp(-horizon*horizon*358.)*(.62+.38*smoothstep(-.36,.1,R.x));
        float star=pow(saturate(dot(R,normalize(float3(.49,.819,.31)))),153.);
        // A curved pool of sky near the upper lid. Break the broad
        // reflection at the distant canopy so the pupil remains legible.
        float treeline=grain4(R.xz*float2(7.8,4.1)+.193*R.y).y;
        float window=smoothstep(.13,.61,R.y-.25*(treeline-.49));
        float3 reflected=skyColor*(.021+.168*pow(1.-nv,2.))*window*aperture;
        float side=sign(i.rest.x);
        float2 q=d-float2(-.19-.147*R.x*side,.312+.083*R.y);
        q.y+=.32*q.x;
        q*=float2(6.25,8.12);
        float2 fragment=q+float2(1.74,-.53);
        float4 panes=grain4(floor((q+.11)*float2(4.,2.)));
        float hole=1.-smoothstep(.51,1.24,dot(q,q)+.28*(panes.r-.5));
        float shape=dot(q,q)+.31*(panes.b-.5);
        float catchlight=(.44+.83*smoothstep(.33,.85,panes.g))*hole
                        +.68*exp(-dot(fragment,fragment)*4.24)+.16*exp(-shape*.71);
        float rim=exp(-abs(radius-.916)*39.)*smoothstep(.051,.56,d.y-.51*d.x);
        float3 glint=float3(.822,.949,1.04)*(catchlight+.102*rim+.253*star);
        float3 wet=reflected+float3(.469,.575,.643)*(.026*cloud+.048*bar)*aperture*window;
        linearLight=(base*(.519+.31*up)+wet+glint)*occluded;
        // A third lid wipes from the nasal corner to the outside, pauses,
        // and draws back more slowly. Tear film gathers at the moving rim.
        float time=item.animation.z>1.5?f.departure.z:f.eyeTime.w;
        float phase=fmod(time-.007*side+12.71,12.71);
        float elapsed=phase-(phase<4.924?2.31:7.538);
        float sweep=1.-smoothstep(.019,elapsed<0.?.112:.162,abs(elapsed));
        if(item.animation.z<1.5)sweep=max(sweep,saturate(f.mantle.w));
        float seam=d.x+.118*d.y+.278*d.y*d.y+1.289-2.52*sweep;
        float width=clamp(.67*fwidth(seam),.014,.132);
        float cover=1.-smoothstep(-width,width,seam);
        float fold=exp(-abs(seam+.033)/width);
        float4 fibres=grain4(float2(seam*6.14,d.y*18.1)+fine.rg*.167);
        float3 tissue=float3(.094,.089,.077)*(.47+.49*fibres.g+.33*aperture)*(.52+.48*up);
        float3 film=tissue+.33*wet+.074*glint+.173*base;
        linearLight=lerp(linearLight,film*occluded,cover)+fold*float3(.15,.136,.102)*occluded;
    }
    if(hunter && item.animation.y==1&&i.kind==26) {
        float2 delta=i.uv-fixation(i.rest);
        float rim=length(float2(delta.x*rsqrt(1.-.65*f.kestrel.x*f.kestrel.x),delta.y));
        float shelter=.839+.147*saturate(-delta.y*316.);
        float4 lids=eyeRim(i.rest.x);
        float tear=lids.x,upper=lids.y;
        float shine=exp(-pow((i.rest.y-tear-.00026)*2469.,2.))*lids.z;
        shelter*=1.-.49*exp(-pow((i.rest.y-upper)*638.,2.));
        // The corneal dome picks up a strip of overcast sky and a much
        // smaller bright point. Eye rotation changes the reflected patch.
        // Filter the highlight over its actual area on the sensor. An
        // unresolved glint fades with distance without blinking between
        // samples, and a close view still shows the second cloud edge.
        float2 domed=delta+float2(.00219-.00111*R.x,-.00155-.00049*R.y);
        domed.y+=.189*domed.x;
        float2 footprint=min(.004,fwidth(delta));
        float2 sigma=float2(.000519,.00042);
        float2 width=sqrt(sigma*sigma+.136*footprint*footprint);
        float2 pin=(domed+float2(.00036,.00013))/width;
        float energy=sigma.x*sigma.y/(width.x*width.y);
        float fresnel=.017+.107*pow(1.-nv,3.);
        float3 cloudy=skyColor*fresnel+float3(.052,.06,.072)*
                       exp(-dot(domed/float2(.00286,.000606),domed/float2(.00286,.000606)));
        float cutoff=1.-smoothstep(.0049,.0084,rim);
        float2 echo=pin+float2(.0016,-.00008)/width;
        float spark=energy*(1.19*exp(-dot(pin,pin))+.281*exp(-1.42*dot(echo,echo)));
        linearLight=base*(environment*.968+sunLight*.642+float3(.056,.047,.039))*shelter*lerp(.324,1.,occluded);
        linearLight+=(cloudy*.691+spark)*occluded*cutoff*lerp(.34,1.,shelter);
        linearLight+=float3(.075,.063,.049)*shine*(.41+.59*grain4(i.rest.xy*527.).b)*occluded;
        linearLight+=base*float3(.451,.342,.253)*saturate(-delta.y*332.)*cutoff;
        // Keep the white of the eye shaded where the lids converge.
        // The lacrimal fold covers the innermost few millimetres. Its
        // highlight sits below the wet rim, in the moving aperture.
        float u=lids.w;
        float edge=smoothstep(.03,.34,u)*(1.-smoothstep(.70,.993,u));
        float v=saturate((i.rest.y-tear)/max(upper-tear,.0001));
        float rimShade=1.-smoothstep(.017,.31,min(v,1.-v));
        float caruncle=1.-smoothstep(.048,.16,u+.029*abs(v-.44));
        float medial=smoothstep(.782,.937,1.-u);
        float3 inner=toLinear(float3(.421,.188,.154))*(.47+.26*v);
        linearLight=lerp(linearLight,inner,caruncle*.824);
        linearLight*=lerp(float3(.57,.388,.339),float3(1.,1.,1.),edge);
        linearLight*=1.-.31*rimShade;
        // Light only grazes the sclerotic near the inner and outer corner.
        float ivory=smoothstep(.0051,.00652,rim);
        // The bulge of the eye falls gradually into the shadow of the
        // upper lid. Preserve the warm light scattered from the lower lid.
        float globe=1.-saturate(5.8*(u-.485)*(u-.485));
        float diffuse=(.63+.37*globe)*(.53+.58*(1.-smoothstep(.32,.965,v)));
        float red=exp(-pow((v-.208)*5.,2.));
        linearLight*=lerp(1.,diffuse,ivory);
        linearLight+=float3(.049,.028,.018)*ivory*edge*(.38+.69*red)*occluded;
        float irisShade=1.-smoothstep(.58,.924,v);
        linearLight*=lerp(.614+.414*irisShade,1.,ivory);
        float meniscus=exp(-pow((i.rest.y-tear-.00053)*3152.,2.));
        linearLight+=float3(.201,.191,.186)*meniscus*(.28*edge+.544*medial)*occluded;
        float reflected=exp(-pow((v-.21)*12.,2.)-pow((u-.394)*4.4,2.));
        linearLight+=float3(.055,.054,.051)*reflected*occluded;
        // Diffuse transmission from the cheek below, and a continuous sky
        // return across the tear film. Fade both at the moving lid margins.
        float skyStrip=1.-smoothstep(.00011,.00088+width.y,abs(domed.y+.51*domed.x*domed.x*87.));
        float window=exp(-pow(domed.x*223.,2.))*skyStrip*(.7+.3*skyColor.g);
        float lit=edge*(1.-.89*rimShade)*lerp(.41,1.,occluded);
        float band=saturate((v-.046)*4.31)*(1.-smoothstep(.59,.97,v));
        float3 through=lerp(float3(.014,.008,.002),float3(.028,.03,.034),ivory);
        linearLight+=through*lit*(.33+.67*band)*lerp(smoothstep(.0019,.0032,rim),1.,ivory);
        linearLight+=float3(.014,.023,.025)*window*lit;
        float ridge=exp(-pow((v-.129)*17.,2.))*edge;
        linearLight+=float3(.062,.056,.047)*ridge*(.63+.37*occluded);
        float2 lamp=(domed+float2(-.00121,.00043))/width;
        float pinLight=exp(-dot(pin,pin)*1.23)+.36*exp(-dot(lamp,lamp)*2.91);
        linearLight+=float3(.931,1.,1.142)*energy*pinLight*lit;
        // Fold over the limbus as the iris disappears behind the upper lid.
        linearLight*=1.-.392*smoothstep(.45,.91,v);
    }
    if(hunter && item.animation.y==1) {
        // Only the braided groom uses the baked plait roots. The shorter
        // cut has a separate cap fitted to its own temples.
        if(i.kind==24 && i.rest.y>1.563 && f.field.x<.5) {
            float density=undercoat(i.rest);
            float roots=saturate(.71*density+.29*smoothstep(.163,.94,density));
            float3 coat=wetHair(i,n,view,skyColor,occluded,true);
            linearLight=lerp(linearLight,coat,roots*(1.+.52*(1.-roots)));
        } else if(i.kind==25) {
            bool cap=i.uv.x>.04;
            bool lash=i.rest.y<1.657 && i.rest.z<-.112;
            if(lash)linearLight=lerp(base*.174,linearLight,.183);
            else {
                linearLight=wetHair(i,N,view,skyColor,occluded,cap);
                if(cap)linearLight*=1.32;
            }
            if(f.field.x>.5 && i.rest.y<1.618) {
                // At gameplay distances the chin whiskers project to
                // fractions of a pixel. Let some warm skin light through.
                float fill=smoothstep(.34,1.56,depth)*(1.-smoothstep(-.136,-.084,i.rest.z));
                linearLight+=float3(.038,.021,.012)*fill*(.53+.47*occluded);
            }
        }
    }
    // Nearby seams and scales shield the diffuse sky even when the
    // moving silhouette is smaller than a sun-shadow texel.
    float contact=lerp(1.,i.openness,i.kind==24?.698:i.kind==26?.36:.92);
    if(hunter && i.kind==30 && i.uv.x>.024) {
        // Open seams have a view of both sky hemispheres.
        contact=lerp(contact,sqrt(contact),smoothstep(.21,.926,i.uv.y));
    }
    if(hunter && item.animation.y==2 && i.kind==29) {
        // Mineral plates receive soft light from above. Their own shell
        // blocks the lower hemisphere where a younger plate tucks under
        // the next one. Relief and the exposed outer lip remain reflective.
        float layered=step(.032,i.uv.x);
        float sky=smoothstep(.05,.97,i.openness);
        float roots=1.-smoothstep(.24,.565,i.uv.y);
        contact*=lerp(.68+.32*sky,(.34+.66*sky)*(.985-.29*roots),layered);
    }
    if(hunter && i.kind==24) {
        // Apertures in the head are many times smaller than a sun texel.
        // Preserve the dark return while letting light wrap over the rims.
        float cavity=1.-smoothstep(.045,.351,i.openness);
        contact*=1.-.714*cavity;
    }
    if(hunter) {
        // Light spilling through a break in the clouds is sharpest at the
        // wet contour, where it reflects toward the camera at grazing angles.
        float water=i.kind==25?(i.uv.x>.04?.039:.41):i.kind==29?.95:i.kind==30?.83:
                    i.kind==40?.54:i.kind==24?.36:.34;
        if(i.kind==24&&i.rest.y>1.563)water*=1.-.95*undercoat(i.rest);
        float3 back=unitOr(view+f.sun.xyz,N);
        float h=saturate(dot(back,N));
        float facing=saturate(.19+.81*dot(N,f.sun.xyz));
        float thin=pow(1.-nv,3.)*facing;
        float crisp=pow(h,lerp(246.,83.,rough))*facing;
        float rim=thin*(.57+.57*flake.y)+crisp*(.67+.81*fine.z);
        // The transmitted glint is narrow at the edge of each filament.
        if(i.kind==25&&i.uv.x<.002&&i.rest.y>1.667)
            rim+=1.42*pow(1.-nv,5.)*smoothstep(.33,.94,N.y)*fine.z;
        linearLight+=float3(1.,.811,.598)*water*rim*occluded*(.18+.82*shadow);
        if(i.kind==24) {
            float pinna=smoothstep(.068,.078,abs(i.rest.x))*(1.-smoothstep(.036,.059,abs(i.rest.y-1.61)));
            float through=pow(saturate(dot(view,-f.sun.xyz)),2.);
            linearLight+=float3(.234,.051,.013)*through*pinna*occluded;
        }
    }
    if(!hunter && i.kind==63) {
        float2 face=(float2(frac(i.uv.x*3.),i.uv.y)-.5)*(.276/.135);
        float dist=length(face);
        // Reflected sky below the hood and a thin arc at the edge
        // of the recessed glass. The enamel stays legible in shade.
        float arc=length(face+float2(.063*view.x,.117+.071*view.y));
        float glint=1.-smoothstep(.002,.027,abs(arc-.942));
        float band=.5+.5*face.y+.201*view.y;
        float light=smoothstep(.617,.671,band)*(1.-smoothstep(.797,.925,band));
        float3 sky=float3(.551,.721,.813);
        float3 lens=sky*(.008+.021*light+.059*glint)*(.69+.42*fine.b);
        float rim=1.-smoothstep(.764,.986,dist);
        linearLight+=base*float3(.197,.212,.226)*(.56+.44*rim)*(.47+.53*skyAccess);
        linearLight+=lens*(.43+.57*rim);
        contact=.878+.122*contact;
    }
    if(!hunter && item.animation.y>=13.) {
        float stripe=pow(saturate(1.-abs(.34-R.y)),19.);
        float facing=saturate(.43+.57*R.y);
        float3 shine=float3(.736,.851,.943)*(.046*facing+.14*stripe+.09*fr);
        linearLight+=shine*occluded*(1.-.91*rough)*(.54+.46*skyAccess);
        if(i.kind==31) {
            float wave=.5+.5*sin(193.*i.rest.y-47.*i.rest.z+8.*dot(n,view));
            float glow=.067+.085*wave+.093*item.animation.z+.327*item.animation.w;
            linearLight+=float3(1.,.344,.086)*glow*(.5+.5*i.openness);
            linearLight+=float3(.734,.884,1.)*(.576*stripe+.14*fr)*occluded;
        } else if(i.kind==29 || i.kind==6) {
            linearLight+=base*(.092+.129*up)*occluded;
        }
    }
    float3 surf=toDisplay(linearLight*mat.occlusion*contact);
    float wet=saturate(up*.83+.035);
    if(!hunter && i.kind==10) {
        if(item.animation.y==.5||item.animation.y==.375) {
            // Window glass reflects an entire cloud. A shaded cornea
            // catches a thin upper rim beneath the brow.
            float sparkle=pow(saturate(dot(R,normalize(float3(-.29,.69,-.58)))),54.);
            float3 irid=toDisplay(max(.001,linearLight*1.31))*float3(1.12,.94,.82);
            surf=irid*.66+.052*i.color+toDisplay(skyColor)*(.022+.058*fr+.14*sparkle);
            if(item.animation.y==.375) {
                float dome=smoothstep(.18,.78,R.y)*(1.-smoothstep(.81,.98,R.y));
                surf+=toDisplay(skyColor)*(.124*dome+.18*sparkle)+.121*i.color;
            }
        } else surf=lerp(surf,toDisplay(skyColor)*(.62+large*.14),.5+fr*.41);
    }
    if(!hunter && i.kind==39)surf=roomGlass(p,n,view,R,i.color,large,depth);
    // Receiver metalwork and the strip lights sit slightly proud of the slab.
    bool receiver=!hunter&&abs(p.y-f.beacon.y)<.036&&length(p.xz-f.beacon.xz)<2.5;
    bool concrete=!hunter&&i.kind==0&&(abs(p.y)<.021||abs(p.y-f.beacon.y)<.021);
    if(up>.93&&(receiver||concrete)) {
        bool upper=p.y>2.;
        if(!upper) {
            surfaceAO*=coverShade(p,f.coverA)*coverShade(p,f.coverB);
            float2 tunnel=float2(min(abs(p.x-4.79),abs(p.x-10.22)),max(abs(p.z+2)-4.22,0));
            surfaceAO*=1-.5*exp(-1.7*length(tunnel));
            float stepBase=length(float2(max(abs(p.x-1.8)-1.88,0),abs(abs(p.z+2)-12.)));
            surfaceAO*=1-.42*exp(-stepBase*3);
        }
        if(!mirror && (upper?f.eyeTime.y>f.beacon.y:f.screen.z<p.y+.009)) {
            float2 uv=i.h.xy/f.screen.xy;
            float2 cell=p.xz*2.65;
            float4 seed=grain4(floor(cell));
            float2 d=frac(cell)-lerp(.29,.71,seed.xy);
            float age=frac(f.eyeTime.w*1.46+seed.z);
            float impact=(1.-age)*exp(-abs(length(d)-.29*age)*101);
            float2 delta=(flake.rg-.5)*.006+(fine.rb-.5)*.0028+impact*d*.14;
            float3 ref=toDisplay(mirrored(uv+delta,upper));
            // A broken film reflects a little sky even off the puddles.
            float coat=lerp(.079,.396,ripple)+(.17+.39*ripple)*fr;
            if(!concrete)coat=(.229+.418*fr)*(1.-emissive);
            surf=lerp(surf,ref*.953,saturate(coat));
            surf+=.19*impact*ripple;
        }
    }
    if(up>.93&&concrete) {
        // Concrete layers 0 and 1 carry the ground contacts generated by
        // the material cooker. Include them on both sides of the mirror.
        bool deck=p.y>2.;
        float2 uv=deck?(p.xz+float2(12,7))/float2(28,10):(p.xz+float2(16,25))/float2(38,46);
        float mask=reliefMap.SampleLevel(clampSampler,float3(uv,deck?1.:0.),0).a;
        surfaceAO*=lerp(1.,mask,.79);
    }
    if(!hunter&&!mirror&&up>.56) {
        // Keep the feet grounded over the receiver, stair treads and cargo.
        float3 d0=abs(p-f.soles[0].xyz),d1=abs(p-f.soles[1].xyz);
        float3 d2=abs(p-f.soles[2].xyz),d3=abs(p-f.soles[3].xyz);
        [branch]if(min(dot(d0,d0),dot(d1,d1))<1.69)
            surfaceAO*=footShade(p,f.soles[0],f.footAxis.xy)*footShade(p,f.soles[1],f.footAxis.xy);
        [branch]if(min(dot(d2,d2),dot(d3,d3))<1.69)
            surfaceAO*=footShade(p,f.soles[2],f.footAxis.zw)*footShade(p,f.soles[3],f.footAxis.zw);
    }
    surf*=surfaceAO;
    if(emissive<.1) {
        float3 glow=lamps(p,N,view,base+.012,rough);
        surf=toDisplay(toLinear(surf)+glow*mat.occlusion*contact*surfaceAO);
    }
    if(item.animation.y==3 && item.animation.z<.5) {
        float3 spill=item.animation.w>=1.?float3(.001,.031,.026):float3(.044,.018,.002);
        surf+=spill*(.8+.2*sin(f.eyeTime.w*4));
    }
    if(f.beacon.w>0. && p.y>3.51 && abs(p.x-f.beacon.x)<4 && abs(p.z-f.beacon.z)<4) {
        float3 d=p-f.beacon.xyz;
        float rim=abs(length(d.xz)-2.08);
        float3 spill=f.beacon.w==2.?float3(.083,.88,.83):f.beacon.w==3.?float3(1.,.33,.07):
                     f.beacon.w==4.?float3(1.,.15,.06):float3(.91,.81,.56);
        float glow=exp(-7.*rim-4.*abs(d.y))+.94*exp(-2.94*length(d));
        surf+=spill*glow*(.171+.067*cos(f.eyeTime.w*(f.beacon.w==4.?9.1:3.6)))*(.61+wet*.39);
    }
    surf=lerp(surf,c*(1.2+.13*emissive),saturate(emissive));
    bool local=item.animation.z<0;
    float grace=item.animation.z>1.5?0.:(local?f.interaction.z:f.interaction.w);
    if(hunter && abs(i.rest.x)>.228 && i.rest.y<.974) {
        // The right wrist powers up at a transfer or recall. The left
        // answers only an actual, confirmed trace, even with the HUD off.
        bool right=i.rest.x>0;
        float charge=item.animation.z>1.5?f.grip.w:(local?f.control.z:f.control.w);
        float protection=smoothstep(.0,.091,grace);
        float tracking=item.animation.z>1.5?0.:f.interaction.x;
        charge=right?max(charge,protection):smoothstep(.02,.16,tracking);
        if(item.animation.y==1 && i.rest.y>.882 && abs(i.rest.x)>.293) {
            // Use the existing wrist transducer, including the dark bezel.
            float2 uv=i.rest.yz-float2(.91,-.051);
            float2 lens=abs(uv)/float2(.0057,.016);
            float face=1.-smoothstep(.92,1.06,max(lens.x,lens.y));
            float bars=1.-smoothstep(.31,.51,abs(frac(uv.y*87.+.5)-.5));
            float3 lamp=float3(.047,.934,.813);
            float lit=smoothstep(-.044,.044,(right?grace:tracking)-(.5+uv.y/.032));
            if(!right || protection>.0)lamp*=.23+1.95*lit;
            surf=lerp(surf,lamp*(.42+.74*bars),face*charge);
            surf+=lamp*.136*exp(-.84*dot(lens,lens))*charge;
        } else if(item.animation.y==2 && abs(i.rest.x)>.431 && charge>.0) {
            // Irregular, narrow windows between the growth lines in the
            // outer forearm plate. They remain part of the moving shell.
            float2 local=i.rest.yz-float2(.783,-.039);
            float2 uv=float2(local.x-.287*local.y,local.y+.31*local.x);
            uv.x+=.005*sin(uv.y*74.)+.0026*(fine.r-.5);
            float row=floor(.5+uv.x/.018);
            float y=uv.y-.0065*sin(row*3.47);
            float2 q=float2((uv.x-.018*row)/.0041,y/(.039-.004*min(3.,abs(row))));
            float amount=saturate((3.-abs(row))*.89)*charge*smoothstep(.445,.472,abs(i.rest.x));
            float glow=exp(-dot(q,q));
            float halo=exp(-.073*dot(q,q));
            float3 gold=lerp(float3(.956,.302,.057),float3(1.17,.767,.231),glow);
            if(!right) {
                float wave=.28+.96*smoothstep(.0,.16,tracking-(row+2.)*.165);
                gold=wave*float3(.184,.908,.984);
                halo*=.17;
            }
            surf=lerp(surf,gold,amount*saturate(1.57*glow));
            surf+=float3(.232,.082,.019)*halo*amount;
        }
    }
    if(hunter) {
        // A real light sweeps the visible material. Depth testing keeps it
        // off hidden opponents and the effect is absent on a lost track.
        float edge=pow(1.-nv,2.25);
        float progress=f.interaction.x;
        if(item.animation.y==2 && progress>.002) {
            float along=i.rest.y/1.86;
            float distanceToFront=abs(along-progress);
            float lightBand=exp(-distanceToFront*39.);
            float traced=smoothstep(along-.032,along+.02,progress);
            float strength=smoothstep(.0,.12,progress);
            float3 corona=float3(.312,.879,.905);
            // The track is a single advancing line. Carry the same
            // progress along the hands when looking out of Mantle's eyes.
            float leading=local?abs((.914-i.rest.y)*1.68-progress):distanceToFront;
            float seam=1.-smoothstep(.003,local?.041:.016,leading);
            surf+=corona*(.34*lightBand+traced*(.072+.23*edge))*strength;
            surf+=float3(.576,.911,.96)*seam*(.426+.279*fine.r)*strength;
            if(local)surf+=corona*(.16+.17*edge)*progress*progress;
        } else if(item.animation.y==1 && progress>.002) {
            // Emit at the copper contacts and the cuffs. A broad halo over
            // the entire face washed out both irises at the decisive moment.
            float3 q=float3(abs(i.rest.x),i.rest.yz);
            float2 offset=q.xy-float2(.065,1.633);
            float temple=exp(-length(offset)*139.)*(1.-smoothstep(-.092,-.062,q.z));
            float sensor=1.-smoothstep(.035,.092,length(q-float3(.337,.91,-.051)));
            float signal=progress*(.73+.27*sin(progress*24.));
            float emitter=i.kind==6?1.8:i.kind==24?.483:.09;
            surf+=float3(.214,.779,.826)*signal*(temple*emitter+sensor*(.33+.63*edge));
        }
        if(f.touch.w>0. && item.animation.z<=1.5) {
            // Only the actual fingertip and the cloth or shell it meets
            // pick up the amber flash. No cue through intervening cover.
            float age=.245-f.touch.w;
            float distance=length(i.pos-f.touch.xyz);
            float front=age*1.59+.046;
            float band=exp(-pow((distance-front)*36.,2.));
            float core=exp(-distance*8.83);
            float decay=1.-smoothstep(.033,.245,age);
            float film=.65+.31*fine.y+.22*edge;
            surf+=float3(1.,.474,.128)*decay*film*(.79*core+.37*band);
            // The receiving player's shoulder lies below their field of
            // view. Light travels back through the gill rays and reflects
            // across the lower cornea so the other view reads the touch.
            if(item.animation.y==2) {
                float answer=0.;
                if(i.kind==30 && i.uv.x>.024) {
                    float ray=14.*(i.uv.x-.04)/.94;
                    float strand=1.-smoothstep(.025,.16,abs(frac(ray+.5)-.5));
                    float flow=exp(-pow((i.uv.y-.62+4.87*age)*4.36,2.));
                    answer=(.126+.67*strand)*flow*(.584+.48*fine.b);
                } else if(i.kind==27) {
                    float2 iris=2.*i.uv-1.;
                    float crescent=exp(-pow((length(iris*float2(1.28,1.))-.57)*8.,2.));
                    answer=.66*crescent*(1.-smoothstep(-.46,.17,iris.y));
                }
                surf+=float3(.891,.423,.105)*answer*decay;
            }
        }
        float veil=local?f.interaction.y:f.state.w;
        if(item.animation.y==2 && veil!=0. && item.animation.z<=1.5) {
            // A wave leaves the gills and travels across the skin. Use a
            // different motion and hue from Kestrel's rising focus line.
            float spread=length((i.rest-float3(0,1.48,-.136))*float3(1.24,.67,1.54));
            float fan=i.kind==30?1.:0.;
            float4 pores=grainAt(i.rest*float3(59,76,62));
            float pits=smoothstep(.58,.84,.53*pores.b+.47*pores.g);
            // Two waves travel out through each membrane. They follow
            // the folds and continue down the wrists into the fingers.
            bool membrane=fan>.5 && i.uv.x>.024;
            float limb=smoothstep(.29,.37,abs(i.rest.x))*(1.-smoothstep(.91,1.118,i.rest.y));
            float fin=membrane?i.uv.y:saturate((.94-i.rest.y)*1.62);
            float ray=(i.uv.x-.04)*14./.94;
            float tissue=membrane?1.:limb;
            float ridge=membrane?.021*sin(ray*1.73):.044*sin(i.rest.z*28.+i.rest.y*9.);
            float growth=fin+ridge+.028*(pores.g-.5);
            if(veil>0.) {
                float wave=exp(-abs(spread-3.65*(1.-veil))*11.);
                float shine=.73+.27*sin(13.*spread+veil*10.4);
                float3 pearl=float3(.523,.37,.727);
                float power=.393*edge+.013+.205*fan+.18*pits;
                // Let light escape through the membranes. Hard scales
                // pick up just the moving reflection along their rims.
                power*=i.kind==29?.496:1.;
                surf=surf*float3(.944,.866,.976)+pearl*(power*shine+.196*wave);
                surf+=float3(.316,.29,.442)*wave*(.34+.59*edge);
                float beat=sin(veil*5.976-1.59);
                float front=abs(growth-(membrane?.53+.206*beat:.585+.115*beat));
                float doublet=1.-smoothstep(.006,.072,abs(front-.117));
                float crest=smoothstep(.0,.063,veil)*(.501+.36*pores.g);
                surf+=float3(.627,.569,.948)*doublet*tissue*crest;
            } else {
                // In recovery the rays are still. Their light drains
                // from the free edge towards the base of the fan.
                float spokes=1.-smoothstep(.046,.179,abs(frac(ray+.5)-.5));
                float drain=1.-smoothstep(-veil-.186,-veil+.097,growth*.73);
                float pads=smoothstep(.603,.861,growth+.049*pores.b);
                float tissueLight=membrane?spokes*drain:pads*(.46+.36*edge+.28*pits);
                float quiet=smoothstep(.0,.195,-veil);
                surf+=float3(.96,.306,.107)*(-veil)*(.184*edge+.121*pits+.229*fan);
                surf+=float3(.96,.632,.32)*(.736+.28*pores.r)*tissueLight*quiet*tissue;
            }
        }
        if(grace>0.) {
            float pulse=.5+.5*sin(grace*48.);
            float3 halo=item.animation.y==1?float3(.21,.83,.85):float3(1.,.61,.24);
            surf+=halo*(edge*(.19+.23*pulse)+.04)*smoothstep(0.,.09,grace);
        }
        if(dissolves && item.animation.z>1.5) {
            // The silhouette pulls apart from the feet up at the original
            // point of contact. Use a stable bind-space field on both GPUs.
            float age=item.animation.w;
            float2 flowUV=i.rest.xy+float2(-.561,.239)*i.rest.z;
            float4 cell=grain4(flowUV*149.+2.87*grain4(flowUV*39.).rg);
            float keep=i.rest.y*.46+.23*cell.y+.125*flake.x+.14*cell.x-age*1.38;
            clip(keep);
            float3 light=item.animation.y==1?float3(.337,1.,1.09):float3(1.,.662,.238);
            float rim=exp(-keep*8.6);
            surf=surf*.68+light*(.083+.409*edge+.83*rim+.127*cell.b);
        }
    }
    return fogAt(p,surf,depth);
}
float4 hunterColor(Surface i,bool canDissolve) {
    float skin=1.;
    if(i.kind==24&&item.animation.y==1&&item.animation.z<=1.5) {
        // Opaque HDR alpha carries the material mask until reconstruction.
        skin=2.-undercoat(i.rest);
    }
    float3 color=illuminate(i,false,true,canDissolve);
    if(item.animation.y==2.) {
        float blend=item.animation.z<0.?f.hunterState.x:f.field.z;
        if(blend>0.) {
            float l=dot(color,float3(.212,.721,.067));
            float shift=grain4(i.pos.xz*.973+i.pos.y*.61).g;
            color=lerp(color,l*lerp(float3(.55,.94,.73),float3(.82,.93,.89),shift),.77*blend);
        }
    }
    return float4(toLinear(sceneTint(color,i.h.xy/f.screen.xy)),skin);
}
// Test the visible hunter before shading the hundreds of thousands of
// overlapping layers in the plaits, jacket and gills. Only the recall
// echo and first-person clip fallback need late depth writes.
[earlydepthstencil]
float4 actorPS(Surface i):SV_Target {
    return hunterColor(i,false);
}
// Project the understory onto the outer shell once. Unlike a coverage
// mask this stays smooth when the silhouette crosses a sunlit branch.
// Blend with the live water and keep moving ripples behind the hunter.
[earlydepthstencil]
float4 mimicPS(Surface i):SV_Target {
    float3 body=hunterColor(i,false).rgb;
    float3 toEye=f.eyeTime.xyz-i.pos;
    float depth=max(.001,length(toEye));
    float3 n=normalize(i.normal);
    float edge=1.-abs(dot(n,toEye/depth));
    float close=1.-smoothstep(1.6,10.,depth);
    float moving=saturate(length(f.flow.xy)*.49);
    float4 patch=grainAt(i.rest*float3(9.,13.,15.));
    float4 fleck=grainAt(i.rest*float3(49.,55.,41.)+patch.zwx*.59);
    float fold=smoothstep(.22,.78,patch.g*.74+fleck.b*.26);
    // Pigment gathers along wet folds of the skin. Clamp the offset to
    // about a centimetre on the body and reject any foreground sample.
    float2 uv=i.h.xy/f.screen.xy;
    float2 drift=.0068*n.xz+.01*(patch.xy-.5)+.0043*(fleck.rb-.5);
    float2 warped=uv+drift*(f.lens.z/depth)/f.screen.xy*(.83+.41*moving);
    float d=bedDepth.SampleLevel(pointSampler,warped,0);
    if(d<i.h.z||any(warped<0.)||any(warped>1.))warped=uv;
    float3 bark=bedColor.SampleLevel(clampSampler,warped,0).rgb;
    float shadow=.912+.152*fold-.136*edge*edge+.092*(fleck.y-.5);
    bark*=shadow;
    // A nearby hunter can still read the turn of an eye, the membrane
    // and a moving shoulder. At distance the still silhouette dissolves.
    float tell=i.kind==27?.421:i.kind==30?.061:.0;
    float shade=f.field.z;
    float transfer=.971-.404*close-.092*moving-close*tell;
    transfer+=.108*(fold-.5)-edge*edge*(.056+.056*close);
    float gathered=saturate(shade*(transfer+.295*(1.-shade)*(fold-.5)));
    float lens=gathered*lerp(.132,.369,close)*(.69+.49*patch.b);
    float opacity=1.-gathered+lens;
    float3 pigment=body*(1.-gathered)+bark*lens;
    return float4(pigment/max(.001,opacity),opacity);
}
float4 scenePS(Surface i):SV_Target {
    if(item.animation.z<0 && item.animation.z>-1.5 && i.rest.y>shoulderLine())discard;
    return hunterColor(i,true);
}
// Clip submerged geometry before rasterization on devices that expose
// user clip planes. Measure the signed height above each local plane.
Surface clippedActorVS(InVertex v,out float height:SV_ClipDistance0) {
    Surface i=transformSurface(v,true);
    height=mirrorHeight(i.pos.y);
    return i;
}
Surface clippedSceneryVS(InVertex v,uint id:SV_InstanceID,out float height:SV_ClipDistance0) {
    Surface i=woodlandVS(v,id);
    height=mirrorHeight(i.pos.y);
    return i;
}
[earlydepthstencil]
float4 clippedActorPS(Surface i):SV_Target {
    return float4(toLinear(illuminate(i,true,true)),1);
}
[earlydepthstencil]
float4 clippedSceneryPS(Surface i):SV_Target {
    return float4(toLinear(illuminate(i,true,false)),1);
}
float4 mirrorPS(Surface i):SV_Target {
    clip(mirrorHeight(i.pos.y));
    return float4(toLinear(illuminate(i,true,true)),1);
}
// This entry has no sampled reflection binding while the atlas is writable.
float4 mirrorSceneryPS(Surface i):SV_Target {
    clip(mirrorHeight(i.pos.y));
    return float4(toLinear(illuminate(i,true,false)),1);
}
float4 mirrorFoliagePS(Surface i):SV_Target {
    clip(mirrorHeight(i.pos.y));
    return float4(toLinear(greenery(i,true)),1);
}
float4 foliagePS(Surface i):SV_Target {
    return float4(toLinear(sceneTint(greenery(i,false),i.h.xy/f.screen.xy)),1.);
}
[earlydepthstencil]
float4 sceneryPS(Surface i):SV_Target {
    float3 light=illuminate(i,false,false);
    return float4(toLinear(sceneTint(light,i.h.xy/f.screen.xy)),1.);
}
