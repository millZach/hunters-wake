#include "undertow/island.hpp"
#include "undertow/cascade.hpp"
#include <bit>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace undertow {
namespace {
using I=Island;
constexpr float pi=std::numbers::pi_v<float>;
float sq(float x){return x*x;}
float sine(float a){return float(std::sin(double(a)));}
float smooth(float x) {x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);}
float fade(float a,float b,float x){return smooth((x-a)/(b-a));}
float mix(float a,float b,float t){return a+(b-a)*t;}
std::uint32_t jumble(std::uint32_t v) {
    v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;
    return v^(v>>16);
}
float roll(unsigned n){return (jumble(n)>>8)*(1.f/16777216.f);}
struct Dice {
    unsigned k;
    float operator()(){return roll(++k);}
    float operator()(float a,float b){return mix(a,b,(*this)());}
};
float noise(float x,float z,unsigned seed=18731) {
    const int i=int(std::floor(x)),j=int(std::floor(z));
    auto a=[&](int row) {
        auto k=std::uint32_t(i)+std::uint32_t(row)*70487u+seed;
        return mix(roll(k),roll(k+1),smooth(x-i));
    };
    return mix(a(j),a(j+1),smooth(z-j))*2.f-1.f;
}
// A tidal river, a second channel in the east and a narrow gap under
// the receiver leave three very different approaches to the centre.
float channel(float z) {
    return 34.f*sine(z*.0156f)+21.f*sine(z*.032f)+6.f*sine(.067f*z)+4.f;
}
float coast(float x,float z) {
    const float inland=(1-std::sqrt(sq((x-15.f*sine(z*.022f))*.003348f)+sq(z*.002534f)))*290;
    const float runnel=17*noise(x*.013f,z*.013f)+7*noise(x*.042f,z*.042f,713)
                      +2.9f*noise(x*.091f,z*.091f,911);
    // Irregular headlands and sheltered inlets, with a continuous band of
    // deep water at the edge of the survey even on an exposed spring tide.
    auto inlet=[&](float a,float b,float ux,float uz,float span,float width) {
        return 1.f-fade(.08f,1.f,sq(((x-a)*ux+(z-b)*uz)/span)+sq(((x-a)*uz-(z-b)*ux)/width));
    };
    const float bite=69*inlet(239,140,.81f,-.59f,88,35)+62*inlet(-246,-143,.93f,.37f,104,28)+
                     59*inlet(-183,269,.64f,-.77f,82,32)+46*inlet(102,-350,.31f,.95f,75,39);
    return std::min(inland+runnel-bite,std::min(289.f-std::abs(x),388.f-std::abs(z))*1.6f);
}
constexpr std::array<Vec3,2> start{{{-71,0,294},{66,0,-298}}};
float relief(float x,float z) {
    const float edge=coast(x,z);
    const float low=noise(.0091f*x,.0091f*z,29);
    const float roll1=noise(.022f*x,.022f*z,482);
    const float roll2=noise(.057f*x,.057f*z);
    const float ripple=noise(.141f*x,.141f*z,39);
    const float drainage=x-channel(z);
    const float side=std::abs(drainage);
    const float flank=std::abs(x+13*sine(z*.021f)+7*roll1);
    const float rise=std::max(0.f,1-std::abs(flank-151)*.0083f);
    // Folded headlands on either side of the water. Lower transverse saddles
    // give a way around the larger relief without crossing open ground.
    const float teeth=sq(1-std::abs(noise(x*.013f,z*.014f,172)));
    const float crest=(.36f+.64f*teeth)*(.52f+.48f*sine(z*.019f+x*.004f));
    const float valley=fade(11.f,100.f,side);
    float y=4.8f+6.2f*low+3.8f*roll1+1.3f*roll2+.33f*ripple;
    y+=rise*rise*(19+36*crest+10*roll1)+valley*7;
    y=std::max(y,2.15f+roll2);
    const float cut=std::abs(x-136-31*sine(z*.026f)+17*roll1);
    y=mix(y,1.8f+3.7f*fade(0,190,std::abs(z))+.72f*roll1+.26f*ripple,
          .86f*fade(33,3,cut)*fade(254,141,std::abs(z)));
    // Broken shoulders above the two low transverse approaches.
    float fold=fade(110,14,std::abs(x+154.f+17.f*roll1));
    fold*=fade(178,58,std::abs(z-63.f));
    y+=fold*(27+8*roll1+4.3f*roll2);
    y+=fade(120,30,std::abs(x-160.f))*fade(98,13,std::abs(z+213.f))*(16+7*roll1);
    y+=valley*(noise(x*.045f,z*.043f,7164)*2.9f+.61f*ripple);
    float bed=side-5.6f-2.8f*roll1-1.65f*roll2;
    y=mix(-.347f+.13f*ripple+.16f*roll1,1.4f+roll2*.42f,fade(-3.6f,6.5f,bed))+
        fade(4,49,bed)*y;
    const float wave=.21f*ripple+.53f*roll2;
    y=mix(std::min(1.53f,edge*.166f)+wave,y,fade(4,46,edge));
    const float station=std::max(std::abs(x-3)-18,std::abs(z+2)-22);
    y=mix(-.025f,y,fade(0,22,station));
    if(x>-167.f&&x<52.f&&z>20&&z<126) {
        const auto [mid,level,half]=I::runoff(x);
        const float bank=std::abs(z-mid)-half;
        const float weight=fade(-167,-127,x)*fade(52,35,x)*fade(31,2.5f,bank);
        const float stream=level-.42f+fade(-1.2f,2.4f,bank)*1.13f+.106f*ripple+
                           fade(1.8f,29.f,bank)*(10+4*roll2+4*roll1);
        y=mix(y,stream,weight);
    }
    // Under the alien settlement the original masonry reaches the water.
    const float hall=std::max(std::abs(x+40)-17,std::abs(z-5)-32);
    y=mix(-.19f,y,fade(-1,25,hall));
    for(const auto p:start) {
        const float r=std::sqrt(sq(x-p.x)+sq(z-p.z));
        y=mix(3.1f,mix(3.1f,y,fade(11,39,r)),fade(8,13,r));
    }
    return std::round(std::max(-15.f,y)*256.f)/256.f;
}
void attach(Island& land,Collider b) {
    auto left=I::col(b.lo.x),right=I::col(b.hi.x),top=I::row(b.lo.z),bottom=I::row(b.hi.z);
    for(int z=top;z<=bottom;++z)for(int x=left;x<=right;++x)
        land.grid[z*I::cx+x].solids.push_back(unsigned(land.trunks.size()));
    land.trunks.push_back(b);
}
// The projecting stair and shell gateway follow the stone courses in
// causeway.span and vaults.rain_hall. The strip is narrow by design.
// Preserve the actual flooded ground below it for the terrain mesh.
struct Walk {
    float z,y,half;
};
Walk hall(float x) {
    if(x>=-24.6f)return {6.6f,mix(-.14f,1.44f,std::clamp((-x-19.4f)/5.2f,0.f,1.f)),1.88f};
    if(x>-43.1f) {
        const float t=(x+43.1f)/18.5f;
        const float bend=sine(t*pi);
        return {6.6f+2.13f*bend,4.53f-3.09f*t+.34f*bend,1.65f};
    }
    if(x>-46.035f)return {6.6f,4.468f+.064f*fade(-45.22f,-43.04f,x),1.655f};
    return {6.6f,3.60f+.868f*std::clamp((x+47.875f)/1.84f,0.f,1.f),
            1.53f+.31f*fade(-47.f,-49.f,x)-.43f*fade(-51.6f,-53.7f,x)};
}
void plinth(Island& s) {
    attach(s,{{-56.f,-1,-21.f},{-53.57f,11.f,34.f}});
    // Each pair meets its neighbours at the same X coordinate. Leave
    // the river open on either side of the bridge's freestanding piers.
    float x=-53.57f;
    for(float end:{-37.6f,-24.6f,-19.4f}) {
        while(x<end) {
            float next=std::min(end,x+.5f);
            const auto [mid,y,width]=hall(.5f*(x+next));
            const bool wall=x<-37.6f;
            const float edge=wall?11.f:y+.415f;
            attach(s,{{x,-1,wall?-21.f:mid-width-.34f},{next,edge,mid-width}});
            attach(s,{{x,-1,mid+width},{next,edge,wall?34.f:mid+width+.34f}});
            x=next;
        }
    }
}
void place(Island& land,Plant g) {
    auto& c=land.grid[I::row(g.base.z)*I::cx+I::col(g.base.x)];
    c.plants.push_back(unsigned(land.plants.size()));
    c.low=std::min(c.low,g.base.y-3);
    c.high=std::max(c.high,g.base.y+(g.kind<=Growth::Snag?27.f:4.f)*g.scale);
    land.plants.push_back(g);
}
// Above the walkable shoulders the rock breaks into a broken pair of
// crests and a few narrow coastal fins. Each tooth is part of the
// authoritative ground mesh, so a sight line follows the skyline.
void headlands(Island& s) {
    struct Rib {float x,z,rx,rz,rise,lean,flute;};
    constexpr Rib peaks[]{
        {-163,36,27,29,42,-.31f,.76f},{-154,48,18,23,33,-.18f,.58f},
        {-174,14,16,23,36,-.63f,.3f},{-142,41,16,14,40,.11f,.77f},
        {-160,98,28,25,44,.32f,.53f},{-168,111,19,32,31,.37f,.47f},
        {-178,126,13,21,39,-.43f,.62f},{-147,94,22,15,39,.29f,.47f},
        {-175,77,21,32,42,.12f,.66f},{-157,66,21,23,31,-.23f,.45f},
        {-152,79,19,19,30,.13f,.44f},{-128,95,12,9,21,-.12f,.58f},
        {-139,-160,18,24,49,-.53f,.61f},{-154,-183,16,25,31,-.29f,.61f},
        {152,-224,15,23,43,-.58f,.63f},{165,-218,14,17,27,.45f,.67f},
        {186,6,13,29,34,.31f,.58f},{199,21,9,21,19,.21f,.45f},
        {126,194,13,19,23,-.6f,.51f},{-243,-65,10,19,19,.11f,.42f}
    };
    std::vector<float> extra(I::nx*I::nz);
    for(auto [x,z,a,b,top,lean,cut]:peaks) {
        for(int j=std::max(1,int((z-b-I::minZ)/I::spacing)-1);j<I::nz-1;++j) {
            const float dz=(I::minZ+j*I::spacing-z)/b;
            if(dz>1.1f)break;
            for(int i=1;i<I::nx-1;++i) {
                const float xx=I::minX+i*I::spacing,zz=I::minZ+j*I::spacing;
                const float dx=(xx-x)/a+lean*dz;
                if(std::abs(dx)>1.2f)continue;
                const float flute=noise(xx*.173f,zz*.101f,488);
                const float fault=noise(xx*.082f+zz*.031f,zz*.075f,1727);
                const float radius=std::sqrt(dx*dx+dz*dz);
                const float line=std::max(std::abs(dz),std::abs(dx+.31f*dz));
                const float edge=std::max(0.f,1.f-mix(radius,line,cut)+.083f*fault+.038f*flute);
                float y=top*std::sqrt(edge)*(.51f+.43f*edge+.158f*flute+.221f*fault);
                if(edge>0)y+=std::min(2.1f,edge*20)*sine(y*.5f+flute);
                auto& h=extra[j*I::nx+i];h=std::max(h,y);
            }
        }
    }
    // A short, steep lip behind the pool sets the height of the falls.
    for(int j=0;j<I::nz;++j)for(int i=0;i<I::nx;++i) {
        const float x=I::minX+i*I::spacing,z=I::minZ+j*I::spacing;
        const auto k=j*I::nx+i;
        // Long, interrupted aretes frame the spillway. Displace across the
        // bedding before sampling the crest so a spur ends in a crooked
        // wall rather than a circular mound. Drainage notches cut into it.
        if(x>-222&&x< -102&&z>-44&&z<179) {
            struct Knot {float along,y;};
            constexpr Knot rim[]{
                {-96,20},{-28,47},{-8,76},{4,82},{9,98},{17,92},{26,110},
                {32,113},{33,127},{37,124},{42,148},{46,152},{48,136},
                {51,144},{55,135},{57,110},{61,109},{68,91},{74,89},
                {85,104},{89,128},{94,132},{99,117},{103,125},{108,118},
                {114,116},{117,102},{122,104},{131,88},{149,80},{168,50},{240,15}
            };
            const float fault=noise(x*.064f,z*.049f,5174);
            const float seam=noise(x*.139f,z*.195f,811);
            const float w=z+.289f*(x+154)+2.3f*fault+1.14f*seam;
            float roof=0;
            for(unsigned j=1;j<std::size(rim);++j)if(w<rim[j].along) {
                const auto a=rim[j-1],b=rim[j];
                roof=mix(a.y,b.y,(w-a.along)/(b.along-a.along));
                break;
            }
            const float dx=x+157+8*sine(z*.087f)+5*sine(z*.169f+2.17f)+3*fault;
            const float strata=std::abs(dx)*(.67f+.11f*seam)+.053f*sq(dx);
            const float flute=1.f-std::abs(noise(x*.108f-z*.056f,z*.073f,5104));
            const float erosion=(10.61f*flute+7.7f*seam+8.9f*fault-5.4f)*fade(2,11,std::abs(dx));
            const float shoulder=roof-strata+erosion-(w>60&&w<85?fade(-138,-127,x)*19.f:0.f);
            extra[k]=std::max(extra[k],shoulder-s.ground[k]);
        }
        if(x>=-167.f&&x< -126.f&&std::abs(z-72)<23.f) {
            float band=fade(-167,-149,x)*fade(-126,-132,x)*fade(22,9,std::abs(z-72));
            const float top=89.6f+noise(x*.21f,z*.16f)*3.4f+
                (1.f-fade(5,11,std::abs(z-72)))*.68f+std::abs(z-72)*.37f;
            extra[k]=std::max(extra[k],band*(top-s.ground[k]));
        }
        s.ground[k]+=std::round(extra[k]*256.f)/256.f;
        if(x>=-158&&x<=-126&&z>50&&z<94) {
            const float mix=cascade::influence(x,z);
            const float sill=std::lerp(s.ground[k],cascade::bed(x,z),mix);
            s.ground[k]=std::round(sill*256.f)/256.f;
        }
    }
    // Ground triangles at the steep feet are still visible. Mark only
    // the faces beneath the sheer outcrops as non-walkable.
    s.steep.resize((I::nx-1)*(I::nz-1));
    for(int j=0;j<I::nz-1;++j)for(int i=0;i<I::nx-1;++i) {
        const auto* e=&extra[j*I::nx+i];
        s.steep[j*(I::nx-1)+i]=std::max({e[0],e[1],e[I::nx],e[I::nx+1]})>1.25f;
    }
}
void grow(Island& s) {
    // One jittered sample per cell. Elevation, wet ground and the same
    // low-frequency noise give the thickets natural gaps and corridors.
    Dice rnd{74101};
    for(int j=-400;j<400;j+=5)for(int i=-300;i<300;i+=5) {
        const float x=i+rnd(.5f,4.5f),z=j+rnd(.5f,4.5f);
        const auto y=s.soil(x,z);
        if(y<.81f || s.cliff(x,z) || I::waterAt({x,y,z},0)>y-.22f || (std::abs(x-3)<23 && std::abs(z+2)<29) ||
           (std::abs(x+39)<21 && std::abs(z-6)<37))continue;
        bool clearing=false;
        for(auto p:start)clearing|=sq(x-p.x)+sq(z-p.z)<sq(11.f);
        if(clearing)continue;
        float stand=noise(x*.021f,z*.021f,1781);
        float heath=noise(x*.078f,z*.078f,97122);
        float route=std::abs(x-channel(z))-13.f;
        const float probability=(.772f+.395f*stand+.249f*heath)*fade(0,1.7f,y)*(.19f+.81f*fade(1,5,std::abs(route)));
        const auto stream=I::runoff(x);
        float skyline=fade(42,83,y+stand*12);
        float basin=x>-141&&x<43?fade(stream.half+19,stream.half,std::abs(z-stream.z)):0.f;
        const float density=(1.f-.973f*skyline)*(1.f-.837f*basin);
        float yr=rnd(0,2*pi);
        const float n=rnd();
        const Vec3 at{x,y,z};
        if(n<probability*density) {
            const float r=rnd();
            Growth kind=r<.32f?Growth::Cedar:r<.60f?Growth::Pine:r<.93f?Growth::Fir:Growth::Snag;
            const float scale=rnd(.49f,1.17f)*(1+.28f*stand)*(1.f-.37f*skyline);
            const float radius=scale*(kind==Growth::Cedar?.369f:kind==Growth::Snag?.25f:.292f);
            if(y>16.f&&!s.open(at,radius+.66f))continue;
            place(s,{at,yr,scale,kind});
            attach(s,{{x-radius,y-1,z-radius},{x+radius,y+13*scale,z+radius}});
        } else if(rnd()<.376f+.196f*skyline+.349f*basin) {
            const float scale=rnd(.49f,1.78f)*(1.f+.21f*skyline-.42f*basin);
            const float r=.776f*scale;
            if(!s.open(at,r+.77f))continue;
            place(s,{at,yr,scale,Growth::Boulder});
            attach(s,{{x-r,y-1,z-r},{x+r,y+1.06f*scale,z+r}});
        }
    }
    for(int j=-400;j<400;j+=3)for(int i=-300;i<300;i+=3) {
        const float x=i+rnd(0,3),z=j+rnd(0,3),y=s.soil(x,z);
        if(y<.35f || s.cliff(x,z) || I::waterAt({x,y,z},0)>y+.09f || (std::abs(x-3)<19 && std::abs(z+2)<26) ||
           (std::abs(x+40)<18 && std::abs(z-6)<35))continue;
        bool clearing=false;
        for(auto p:start)clearing|=sq(x-p.x)+sq(z-p.z)<sq(6.f);
        if(clearing)continue;
        const float brush=noise(x*.065f,z*.065f,1773);
        if(rnd()>.764f+.386f*brush)continue;
        const auto kind=y<1.05f?Growth::Grass:brush>.23f?Growth::Brush:rnd()<.69f?Growth::Fern:Growth::Grass;
        place(s,{{x,y,z},rnd(0,pi*2),rnd(.622f,1.383f),kind});
    }
}
// The walking slope limiter can lower a bank next to a deep gully.
// Restore the minimum bed, then carry its grade *outward* into the gully.
// Otherwise the tributary has a free edge and runs in mid-air.
void supportStream(Island& s) {
    constexpr float grade=.706f*I::spacing;
    std::vector<float> bed(s.ground.size(),-50.f);
    for(int i=0;i<I::nx;++i) {
        const float x=I::minX+i*I::spacing;
        if(x< -130.f||x>42.f)continue;
        const auto [mid,level,half]=I::runoff(x);
        for(int j=0;j<I::nz;++j) {
            const float z=I::minZ+j*I::spacing;
            const float edge=std::abs(z-mid)-half;
            if(edge>4.3f)continue;
            const float shelf=fade(-1.52f,1.48f,edge);
            const float stone=.11f*noise(x*.53f,z*.47f,5707)+.074f*noise(x*.29f,z*.23f,3719);
            const float rim=level-.408f+.841f*shelf+stone;
            bed[j*I::nx+i]=std::round(rim*256.f)/256.f;
        }
    }
    auto raise=[&](int i,int j){bed[i]=std::max(bed[i],bed[j]-grade);};
    for(int j=0;j<I::nz;++j) {
        for(int i=1;i<I::nx;++i)raise(j*I::nx+i,j*I::nx+i-1);
        for(int i=I::nx-2;i>=0;--i)raise(j*I::nx+i,j*I::nx+i+1);
    }
    for(int i=0;i<I::nx;++i) {
        for(int j=1;j<I::nz;++j)raise(j*I::nx+i,(j-1)*I::nx+i);
        for(int j=I::nz-2;j>=0;--j)raise(j*I::nx+i,(j+1)*I::nx+i);
    }
    for(std::size_t i=0;i<bed.size();++i)s.ground[i]=std::max(s.ground[i],bed[i]);
    // Keep the original survey and random sequence outside the work.
    // At this point each woody plant and stone owns one consecutive solid.
    unsigned solid=0;
    for(auto& plant:s.plants) {
        auto& p=plant.base;
        float before=p.y;p.y=s.soil(p.x,p.z);
        auto& c=s.grid[I::row(p.z)*I::cx+I::col(p.x)];
        c.high=std::max(c.high,p.y+(plant.kind<=Growth::Snag?27.f:4.f)*plant.scale);
        if(plant.kind>Growth::Boulder)continue;
        auto& box=s.trunks[solid++];
        box.lo.y+=p.y-before;box.hi.y+=p.y-before;
    }
}

// Glacial erratics divert the current into narrow races. Keep the line
// through each ford open and give every large exposed stone a solid.
void riverStones(Island& s) {
    Dice random{411903};
    for(float x=-124.f;x<38.f;x+=random(1.13f,2.92f)) {
        const auto [mid,level,half]=I::runoff(x);
        const float side=random()<.5f?-1.f:1.f;
        const float reach=random(.17f,1.124f);
        const float width=random(.56f,1.19f);
        const int count=random()<.47f?3:1;
        for(int j=0;j<count;++j) {
            const float px=x+j*random(.59f,1.17f);
            const float z=mid+side*half*reach+j*random(-.69f,.69f);
            const float y=s.soil(px,z);
            const float size=width*(j?random(.389f,.73f):1.f);
            const float turn=random(0,2*pi);
            const float r=.785f*size;
            if(y>level+.45f||y+size*.86f<level+.043f)continue;
            if(std::abs(px+74)<3.2f||std::abs(px+123)<1.6f||!s.open({px,y,z},r+.37f))continue;
            place(s,{{px,y,z},turn,size,Growth::Boulder});
            attach(s,{{px-r,y-.75f,z-r},{px+r,y+.966f*size,z+r}});
        }
    }
}
// Outcrops follow the tide contour. Keep groups clustered on the
// exposed points, with bare shingle in between and room to cross the
// sheltered channel. Both clients and the server own the same rocks.
void tidalStones(Island& s) {
    Dice random{3277033};
    for(int j=1;j<I::nz-2;++j)for(int i=1;i<I::nx-2;++i) {
        const float x=I::minX+i*I::spacing,z=I::minZ+j*I::spacing;
        if(std::max(std::abs(x),std::abs(z))<63.f)continue;
        const auto* v=&s.ground[j*I::nx+i];
        const bool coast=sq(x/298.f)+sq(z/396.f)>.539f&&std::abs(x-channel(z))>19.f;
        const float exposure=noise(x*.019f,z*.019f,7143);
        for(int shift:{1,I::nx}) {
            if((v[0]>.14f)==(v[shift]>.14f))continue;
            const float chance=coast?.344f+.393f*exposure:.156f+.131f*exposure;
            if(random()>chance)continue;
            const float t=(.14f-v[0])/(v[shift]-v[0]);
            const float mx=x+(shift==1?t*I::spacing:0),mz=z+(shift==1?0:t*I::spacing);
            const float base=coast?random(.63f,2.45f):random(.399f,.84f);
            const int count=coast?6:3;
            for(int k=0;k<count;++k) {
                const float u=mx+random(-1.64f,1.64f)*base;
                const float w=mz+random(-1.64f,1.64f)*base;
                const float h=s.soil(u,w);
                const float size=k?random(.35f,.89f)*base:base;
                const float yaw=random(0,2*pi);
                if(h>1.52f||h<shallows||h+.76f*size<.116f||size<.391f)continue;
                const float r=.763f*size;
                const Vec3 p{u,h,w};
                if(!s.open(p,r+.18f))continue;
                auto close=[&](Vec3 at){return sq(u-at.x)+sq(w-at.z)<sq(r+2.42f);};
                if(std::any_of(s.caches.begin(),s.caches.end(),[&](auto& q){return close(q.feet);})||
                   std::any_of(s.dens.begin(),s.dens.end(),close))continue;
                place(s,{p,yaw,size,Growth::Boulder});
                attach(s,{{u-r,h-1,w-r},{u+r,h+.961f*size,w+r}});
            }
        }
    }
}

void supplies(Island& s) {
    int site=0;
    for(int i=0;i<2;++i) {
        const float side=i?-1.f:1.f;
        for(int j=0;j<6;++j) {
            Vec3 p=start[i];
            p.x+=side*std::array{-.32f,1.21f,-3.4f,3.7f,-6.55f,6.9f}[j];
            p.z-=side*std::array{3.05f,4.15f,6.84f,7.24f,1.87f,.21f}[j];
            p.y=s.elevation(p.x,p.z);
            s.caches[site++]={p,j%2?Material::Fibre:Material::Wood,j<2?2u:1u};
        }
    }
    Dice dice{31171};
    // Pair the number, value and broad distance bands. Micro-sites and
    // approach cover vary on each side. The highest value is unguarded
    // by the starting barrier only after the hunt opens.
    constexpr int ordinaryPairs=40,glassPairs=10;
    for(int zone=0;zone<ordinaryPairs+glassPairs;++zone)for(int i=0;i<2;++i) {
        bool placed=false;
        for(int k=0;k<1024&&!placed;++k) {
            const bool core=zone>=ordinaryPairs;
            const float d=core?dice(6,44):zone<29?dice(55,293):dice(68,325);
            float z=(i?-d:d)-2;
            float x=core?dice(-54,58):zone<17?channel(z)+dice(-33,33):dice(-227,227);
            if(core && x<20 && x>-61 && d<30)continue;
            Vec3 p{x,s.elevation(x,z),z};
            if(p.y<.67f || I::waterAt(p,0)>p.y-.2f || !s.open(p,1.31f))continue;
            if(std::abs(s.elevation(x+1,z)-p.y)+std::abs(s.elevation(x,z+1)-p.y)>.58f)continue;
            bool clear=true;
            for(int t=0;t<site;++t) {
                const auto& a=s.caches[t].feet;
                if(sq(a.x-x)+sq(a.z-z)<sq(6.f)){clear=false;break;}
            }
            if(!clear)continue;
            s.caches[site++]={p,core?Material::Glass:zone%2?Material::Fibre:Material::Wood,core?2u:1u};
            placed=true;
        }
        if(!placed)throw std::runtime_error("Could not place island salvage");
    }

    // Keep the random sequence for the wider forest and contested center.
    // Redirect the last three ordinary pairs along the two camp approaches.
    constexpr Vec3 trail[3][2]{
        {{-65,0,272.5f},{59.5f,0,-276}},
        {{-56,0,249},{47,0,-257.5f}},
        {{-54,0,230},{49,0,-234}}
    };
    int slot=site-2*(glassPairs+int(std::size(trail)));
    for(auto& pair:trail)for(auto p:pair) {
        p.y=s.elevation(p.x,p.z);
        s.caches[slot++].feet=p;
    }
}
} // namespace

// The same section defines the carved bed, surface strip and shallow
// water tests in the motor. It drains east into the existing tidal cut.
Island::Creek Island::runoff(float x) {
    const float bend=fade(-114,-68,x);
    const float z=72.f+bend*(8.7f*sine(x*.048f)+2.91f*sine(x*.097f+.54f)+1.19f*sine(x*.197f));
    const float width=2.67f+.55f*sine(x*.177f)+.61f*sine(x*.076f+2.8f)+
                      4.6f*fade(-100,-118,x)+1.78f*fade(12,37,x);
    float d=std::clamp(42.f-x,0.f,152.f);
    const float h=-.16f+d*(.146f+.000773f*d)+.34f*sine(d*.147f)-.26f*sine(d*.283f);
    return {z,h,width};
}
float Island::waterAt(Vec3 p,float tide) {
    if(p.x<-128.f||p.x>42.f||p.z<50||p.z>94)return tide;
    auto [mid,y,extent]=runoff(p.x);
    return std::abs(p.z-mid)<extent+1.f?std::max(tide,y):tide;
}
bool Island::cliff(float x,float z) const {
    if(x<minX||x>=-minX||z<minZ||z>=-minZ)return false;
    const int i=std::min(int((x-minX)/spacing),nx-2),j=std::min(int((z-minZ)/spacing),nz-2);
    return steep[j*(nx-1)+i]!=0;
}
float Island::elevation(float x,float z) const {
    if(x>=-53.57f&&x< -19.4f&&z>4.f&&z<11.2f) {
        const auto [mid,height,width]=hall(x);
        if(std::abs(z-mid)<=width+.15f)return height;
    }
    return soil(x,z);
}
float Island::soil(float x,float z) const {
    const auto u=std::clamp((x-minX)/spacing,0.f,float(nx-1));
    const auto v=std::clamp((z-minZ)/spacing,0.f,float(nz-1));
    int i=std::min(int(u),nx-2),j=std::min(int(v),nz-2);
    const float fx=u-i,fz=v-j;
    auto* p=&ground[j*nx+i];
    if(fx+fz<=1)return p[0]+fx*(p[1]-p[0])+fz*(p[nx]-p[0]);
    return p[nx+1]+(1-fx)*(p[nx]-p[nx+1])+(1-fz)*(p[1]-p[nx+1]);
}
bool Island::clearGround(Vec3 a,Vec3 b) const {
    // The difference between ray and terrain is linear inside a triangle.
    // Test each crossing of the three families of triangle edges exactly.
    auto above=[&](float t) {
        return mix(a.y,b.y,t)>.004f+elevation(mix(a.x,b.x,t),mix(a.z,b.z,t));
    };
    const auto edges=[&](float from,float to) {
        auto lo=std::min(from,to),hi=std::max(from,to);
        for(float p=(std::floor(lo/spacing)+1)*spacing;p<hi;p+=spacing)
            if(!above((p-from)/(to-from)))return false;
        return true;
    };
    return above(0)&&above(1)&&edges(a.x,b.x)&&edges(a.z,b.z)&&edges(a.x+a.z,b.x+b.z);
}
bool Island::open(Vec3 p,float margin) const {
    if(cliff(p.x-margin,p.z-margin)||cliff(p.x+margin,p.z-margin)||
       cliff(p.x-margin,p.z+margin)||cliff(p.x+margin,p.z+margin))return false;
    if(elevation(p.x,p.z)<shallows || std::abs(p.x)>width*.5f-margin ||
       std::abs(p.z)>length*.5f-margin)return false;
    bool free=true;
    obstacles(p,margin,[&](const Collider& b) {
        if(p.x>b.lo.x-margin && p.x<b.hi.x+margin && p.z>b.lo.z-margin && p.z<b.hi.z+margin)free=false;
    });
    return free;
}
float Island::canopy(Vec3 p) const {
    float shade=0;
    nearby(p,5,5,[&](const Cell& cell) {
        for(const auto id:cell.plants) {
            const auto& a=plants[id];
            const float dist=sq(a.base.x-p.x)+sq(a.base.z-p.z);
            switch(a.kind) {
            case Growth::Brush:shade+=fade(sq(2.6f*a.scale),0,dist)*.76f;break;
            case Growth::Fern:shade+=fade(sq(2.f*a.scale),0,dist)*.54f;break;
            case Growth::Fir:case Growth::Cedar:case Growth::Pine:
                shade+=fade(25,0,dist)*.69f;break;
            default:break;
            }
        }
    });
    return std::min(shade,1.f);
}
void expandIsland(World& w) {
    if(w.land)return;
    auto island=std::make_shared<Island>();
    auto& s=*island;
    s.grid.resize(I::cx*I::cz);
    s.ground.resize(I::nx*I::nz);
    for(int j=0;j<I::nz;++j)for(int i=0;i<I::nx;++i) {
        const float x=I::minX+I::spacing*i,z=I::minZ+I::spacing*j;
        s.ground[j*I::nx+i]=relief(x,z);
    }
    // Bound extremely steep banks so a projected footstep never climbs a
    // vertical wall. The discrete filter is separable and deterministic.
    constexpr float rise=I::spacing*.778f;
    auto cap=[&](int p,int q) {s.ground[p]=std::min(s.ground[p],s.ground[q]+rise);};
    for(int j=0;j<I::nz;++j) {
        for(int i=1;i<I::nx;++i)cap(j*I::nx+i,j*I::nx+i-1);
        for(int i=I::nx-2;i>=0;--i)cap(j*I::nx+i,j*I::nx+i+1);
    }
    for(int i=0;i<I::nx;++i) {
        for(int j=1;j<I::nz;++j)cap(j*I::nx+i,(j-1)*I::nx+i);
        for(int j=I::nz-2;j>=0;--j)cap(j*I::nx+i,(j+1)*I::nx+i);
    }
    headlands(s);
    for(int i=0;i<2;++i) {
        Vec3 p=start[i];
        p.y=s.elevation(p.x,p.z);
        w.spawns[i]={p,i?-2.93f:.226f};
        p.z+=i?-3.6f:3.6f;
        s.camps[i]=p;
    }
    grow(s);
    supportStream(s);
    riverStones(s);
    for(int i=0;i<2;++i) {
        const float d=i?-1.f:1.f;
        const auto p=s.camps[i];
        auto post=[&](float x,float z,float rx,float rz,float h) {
            const float a=p.x+d*x,b=p.z+d*z;
            attach(s,{{a-rx,p.y-.15f,b-rz},{a+rx,p.y+h,b+rz}});
        };
        post(-2.115f,-1.37f,.145f,.15f,2.59f);
        post(-2.095f,0,.135f,.39f,2.46f);
        post(2.105f,-.42f,.135f,.35f,2.78f);
        post(2.15f,-1.43f,.07f,.08f,.35f);
        post(0,1.02f,2.16f,.48f,1.75f);
        post(-1.36f,-.28f,.15f,.12f,1.88f);
    }
    plinth(s);
    supplies(s);
    // Move one bank deposit under the oculus. Its value and the island
    // total stay fixed. Both roles pay the usual cost at the shared pool.
    s.caches[cacheCount-2]={I::pool,Material::Glass,2};
    // Four dens overlook the shared river crossings, three more flank
    // each route out of camp. Dens live in the frozen survey, never on a peer.
    constexpr std::array<Vec3,herdSize> sites{{
        {-43,0,223},{32,0,148},{-83,0,98},{40,0,-218},{-35,0,-147},{79,0,-97},
        {-53,0,42},{34,0,30},{-38,0,-38},{39,0,-28}
    }};
    for(unsigned i=0;i<herdSize;++i) {
        Dice r{921u+i*819u};
        for(int j=0;j<512;++j) {
            const float delta=3.f+float(j)*.078f;
            Vec3 p=sites[i];
            p.x+=r(-delta,delta);p.z+=r(-delta,delta);
            p.y=s.elevation(p.x,p.z);
            if(p.y<.7f||!s.open(p,1.22f)||std::abs(p.z+2)<26.f)continue;
            if(isGloam(i) && std::abs(p.z+2)>44.f)continue;
            s.dens[i]=p;
            break;
        }
        if(s.dens[i].y<.7f)throw std::runtime_error("Predator outside the island");
    }
    tidalStones(s);
    for(int j=0;j<I::nz-1;++j)for(int i=0;i<I::nx-1;++i) {
        const float x=I::minX+(i+.5f)*I::spacing,z=I::minZ+(j+.5f)*I::spacing;
        const auto y=s.elevation(x,z);
        if(y>.75f)s.dryArea+=I::spacing*I::spacing;
        if(s.open({x,y,z},.32f))s.usableArea+=I::spacing*I::spacing;
    }
    // Include the actual land survey in the gameplay identifier. A station
    // client can't join this session even with matching graphics assets.
    auto stamp=[&](float f){w.mapId^=std::bit_cast<unsigned>(f);w.mapId*=1099511628211ull;};
    for(auto value:w.leafArea){w.mapId^=value;w.mapId*=1099511628211ull;}
    // Bin the visible overhead surfaces in the same cells as trees.
    // They block an elevated view without walling off the passage below.
    for(unsigned id=0;id<w.roofs.size();++id) {
        const auto& face=w.roofs[id];
        int left=I::cx,right=-1,top=I::cz,bottom=-1;
        for(auto p:face) {
            stamp(p.x);stamp(p.y);stamp(p.z);
            left=std::min(left,I::col(p.x));right=std::max(right,I::col(p.x));
            top=std::min(top,I::row(p.z));bottom=std::max(bottom,I::row(p.z));
        }
        for(int j=top;j<=bottom;++j)for(int i=left;i<=right;++i)
            s.grid[j*I::cx+i].roofs.push_back(id);
    }
    for(float v:s.ground)stamp(v);
    for(auto v:s.steep)stamp(float(v));
    for(auto p:s.dens){stamp(p.x);stamp(p.z);}
    for(auto p:s.caches){stamp(p.feet.x);stamp(p.feet.z);stamp(float(p.type));stamp(float(p.amount));}
    for(auto& b:s.trunks){stamp(b.lo.x);stamp(b.lo.z);stamp(b.hi.x);stamp(b.hi.y);stamp(b.hi.z);}
    for(auto p:w.spawns){stamp(p.feet.x);stamp(p.feet.z);stamp(p.yaw);}
    w.land=std::move(island);
}
} // namespace undertow
