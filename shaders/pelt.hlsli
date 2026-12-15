// Gloam. The fur, rosettes and lichen share rest coordinates so the
// individual scales ride with the tail through the shadow and colour passes.
void pantherFinish(Surface i,float3 n,float wet,float depth,inout Finish mat,
                   out float3 dye,out float rough,out float glow) {
    float3 q=i.rest;
    glow=0.;mat.metal=0.;mat.occlusion=1.;mat.normal=n;
    float4 field=grainAt(q*float3(19.,21.,17.));
    float4 tuft=grainAt(q*float3(62.,77.,49.));
    float4 pores=grainAt(q*491.);
    if(i.kind==17) {
        float face=1.-smoothstep(-1.17,-.93,q.z);
        float crown=smoothstep(.46,1.04,q.y);
        float side=smoothstep(.21,.76,abs(i.restNormal.x));
        float detail=1.-smoothstep(2.,10.,depth);
        float2 warp=3.38*field.rg+1.24*tuft.ba;
        // Fur flows to the paws below the shoulders and caudally on the back.
        float angle=.061+.52*crown+.72*smoothstep(.98,1.28,q.z);
        float s,c;sincos(angle,s,c);
        float2 flank=float2(c*q.z+s*q.y,c*q.y-s*q.z);
        float2 back=float2(q.x+.26*q.y+.047*sin(q.y*14.+q.z*6.),q.z-.58*q.y);
        float2 mask=float2(abs(q.x),q.y-.627);
        float2 curl=float2(atan2(mask.y,max(.002,mask.x))*86.,length(mask)*105.+q.z*46.);
        float4 locks=lerp(grain4(back*float2(734.,146.)+warp),
                          grain4(flank*float2(674.,135.)+warp),side);
        float4 sweep=grain4(curl+warp*2.4);
        float4 strands=lerp(locks,.43*sweep+.57*grain4(curl*1.78+warp*4.72+sweep.rg*3.42),face);
        strands=lerp(.5,strands,detail);
        float rosette=1.-smoothstep(.045,.12,abs(.63*field.a+.37*field.g-.62));
        float3 nap=lerp(i.color,float3(.159,.153,.154),.33);
        float fleck=pow(saturate(strands.y),8.)*.219;
        dye=nap*(.46+.37*field.g+.38*tuft.r+.89*strands.x-.241*rosette)+fleck;
        float2 nearEye=float2(abs(q.x)-.088,q.y-.716);
        float socket=exp(-dot(nearEye,nearEye)*870.)*face;
        dye*=1.-socket*.446;
        // Permanent lichen thins gradually towards the shoulders. The
        // surrounding bark and foliage reappear as larger islands in the
        // fur. All octaves use rest space, including the moving tail.
        float4 colony=grainAt(q*8.7);
        float4 clump=grainAt(q*3.75+.32*colony.agr);
        float mantle=smoothstep(-.069,.91,q.z+.34*(colony.g-.4)+.177*(field.z-field.g));
        float bloom=.60*colony.x+.22*field.z+.14*tuft.w+.10*strands.y;
        float moss=mantle*smoothstep(.377,.646,bloom);
        float scale=.37*field.x+.36*tuft.z+.16*tuft.r+.07*pores.x+.04*strands.r;
        float floret=mantle*smoothstep(.522,.633,scale)*smoothstep(.29,.619,bloom);
        float frost=smoothstep(.64,.69,scale)*(1.-smoothstep(.69,.79,scale));
        float3 lichen=lerp(float3(.246,.230,.142),float3(.341,.391,.173),.57*tuft.g+.43*colony.w);
        dye=lerp(dye,lichen*(.46+.42*field.y+.50*strands.z),moss*.853);
        dye=lerp(dye,float3(.611,.60,.50)*(.38+.51*tuft.w+.41*frost+.41*pores.x),floret*.88);
        float dapple=.463*clump.a+.19*clump.b+.21*colony.g+.137*field.z;
        float pigment=saturate(1.29*item.coat.w-1.42*(.62-dapple));
        float maskFur=smoothstep(.21,.66,dapple+.134*strands.w-.045*tuft.x);
        float adapted=item.coat.w*(.43+.57*maskFur)*pigment*(1.-.47*face);
        float3 mimic=lerp(item.coat.rgb,float3(.382,.367,.228),.261*clump.z);
        float streak=.394+.762*tuft.x+.594*strands.r-.196*rosette;
        dye=lerp(dye,mimic*streak,adapted*.996);
        dye+=float3(.226,.213,.146)*adapted*smoothstep(.564,.69,scale);
        float3 fibers=.28*(field.rbg-.5)+.45*(tuft.gbr-.5)+.83*(strands.rgb-.5);
        fibers+=(moss*.314+floret*.422+.10)*(pores.rgb-.5)*detail;
        mat.normal=normalize(n+fibers-n*dot(n,fibers));
        mat.occlusion=clamp(.76+.164*field.r+.157*crown-.116*socket,.46,1.);
        rough=clamp(.56+.186*strands.y+.233*moss+.096*floret-.119*wet,.26,.96);
    } else if(i.kind==6) {
        float wear=smoothstep(.41,.846,.63*tuft.x+.42*pores.y);
        dye=i.color*(.73+.43*pores.r+.21*field.y);
        dye=lerp(dye,float3(.467,.392,.343),.442*wear);
        mat.normal=normalize(n+.184*(pores.gbr-.5)+.093*(tuft.bgr-.5));
        mat.metal=.84-.39*wear;
        rough=.291+.221*pores.b-.198*wet;
    } else if(i.kind==10) {
        dye=i.color;rough=.10;
        if(i.color.r>.85&&i.color.g>.84)glow=.591;
        if(i.color.g<.19&&i.color.r>.25&&q.x>0.) {
            glow=clamp((i.color.r-.21)*(.134+1.04*item.animation.w),0.,.84);
        }
    } else {
        dye=i.color*(.82+.35*pores.g+.10*tuft.x);
        mat.normal=normalize(n+.203*(pores.grb-.5));
        float scar=smoothstep(.617,.662,q.y)*smoothstep(.009,.041,q.x)*(1.-smoothstep(-1.09,-1.01,q.z));
        dye*=1.+scar*(.59*tuft.g+.43*pores.r-.463);
        float jaw=(1.-smoothstep(-1.08,-.96,q.z))*(1.-smoothstep(.574,.669,q.y));
        float grit=smoothstep(.47,.76,.57*field.y+.34*tuft.r+.11*pores.a);
        dye*=1.-jaw*grit*float3(.126,.211,.266);
        rough=.381+.205*pores.r-.13*wet-.147*jaw;
    }
}

// Rain opens the valleys between the sinews and beads on the smooth
// forelimb housings. The finish stays in bind space when the joints move.
void ratchetFinish(Surface i,float3 n,float wet,float depth,inout Finish mat,
                   out float3 dye,out float rough,out float glow) {
    float3 q=i.rest;
    float nearDetail=1.-smoothstep(2.6,13.,depth);
    float4 grain=grainAt(q*float3(19.,23.,16.));
    float4 pits=grainAt(q*float3(91.,115.,100.)+1.97*grain.agr);
    float4 pores=grainAt(q*458.+.897*pits.rgb);
    float3 slope=.095*(grain.bgr-.5)+.136*(pits.arg-.5);
    float pitsWet=smoothstep(.511,.793,.59*pits.w+.411*pores.r);
    mat.metal=0.;
    mat.occlusion=1.;
    glow=0.;
    if(i.kind==17) {
        float back=smoothstep(.47,1.08,q.y);
        // Flow along the muscles on the flanks. Project along the trunk
        // instead of rotating the texture by the per-vertex normal.
        float2 st=float2(q.y+.17*q.x+.049*sin(q.z*8.12-.37*q.x),q.z+.324*q.x);
        float2 warp=1.43*grain.ga+.61*pits.gr;
        float4 folds=grain4(st*float2(122.,37.)+warp);
        float4 fibre=grain4(st*float2(345.,109.)+1.61*warp+.516*folds.ga);
        float joint=1.-smoothstep(.014,.086,abs(.517*grain.a+.39*folds.b+.1*pits.r-.413));
        float chafe=smoothstep(.531,.751,.316*pits.z+.443*folds.g+.257*fibre.a);
        float vein=1.-smoothstep(.008,.034,abs(.727*grain.x+.248*pits.y+.056*folds.z-.468));
        float scale=.769+.233*grain.x+.22*pits.x+.31*(folds.a-.5)+nearDetail*.241*(fibre.x-.5);
        dye=lerp(i.color,float3(.307,.218,.188),.236*back+.171*joint);
        dye=lerp(dye,float3(.707,.625,.548),chafe*.402);
        dye*=scale*(1.-.268*joint);
        dye*=1.-vein*nearDetail*float3(.267,.176,.215);
        slope+=.226*(folds.rbg-.5)+nearDetail*(.254*(fibre.rgb-.5)+.173*(pores.agr-.5));
        rough=clamp(.48+.186*pits.b-.18*wet-.17*pitsWet,.199,.77);
        mat.occlusion=.791+.209*back-.192*joint;
    } else if(i.kind==6) {
        bool hood=q.z<-1.;
        float2 st=float2(q.x+.343*q.y,q.z+.728*q.y);
        float4 gouge=grain4(st*float2(487.,76.)+1.28*grain.ag);
        float wear=smoothstep(.564,.782,.38*gouge.x+.443*pits.z+.21*pores.b);
        float rust=smoothstep(.487,.741,.66*grain.z+.342*pits.a+.079*pores.w);
        dye=i.color*(.63+.428*pits.y+.263*grain.g+.21*(pores.b-.5));
        dye=lerp(dye,float3(.397,.24,.148),rust*(hood?.19:.543));
        dye=lerp(dye,float3(.67,.603,.521),wear*(hood?.46:.58));
        mat.metal=.872-.28*wear-.395*rust;
        slope*=hood?.47:.81;
        slope+=nearDetail*(.087+.161*wear)*(pores.gbr-.5);
        rough=clamp((hood?.217:.362)+.202*rust-.148*wet+.13*(pits.y-.5)-.127*pitsWet,.118,.74);
    } else if(i.kind==23) {
        dye=i.color;
        glow=1.21;
        rough=.18;
    } else {
        dye=i.color*(.68+.32*grain.r+.271*pits.z+.187*nearDetail*(pores.z-.5));
        slope+=.124*nearDetail*(pores.gbr-.5);
        rough=.334+.161*pits.g-.142*wet;
    }
    mat.normal=normalize(n+slope-n*dot(n,slope));
}
