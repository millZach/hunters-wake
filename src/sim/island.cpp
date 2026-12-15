#include "undertow/island.hpp"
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
    const float inland=(1-std::sqrt(sq((x-15.f*sine(z*.022f))*.003512f)+sq(z*.002625f)))*290;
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
    float bed=side-5.6f-2.8f*roll1-1.65f*roll2;
    y=mix(-.347f+.13f*ripple+.16f*roll1,1.4f+roll2*.42f,fade(-3.6f,6.5f,bed))+
        fade(4,49,bed)*y;
    const float wave=.21f*ripple+.53f*roll2;
    y=mix(std::min(1.53f,edge*.166f)+wave,y,fade(4,46,edge));
    const float station=std::max(std::abs(x-3)-18,std::abs(z+2)-22);
    y=mix(-.025f,y,fade(0,22,station));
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
void grow(Island& s) {
    // One jittered sample per cell. Elevation, wet ground and the same
    // low-frequency noise give the thickets natural gaps and corridors.
    Dice rnd{74101};
    for(int j=-400;j<400;j+=5)for(int i=-300;i<300;i+=5) {
        const float x=i+rnd(.5f,4.5f),z=j+rnd(.5f,4.5f);
        const auto y=s.soil(x,z);
        if(y<.81f || (std::abs(x-3)<23 && std::abs(z+2)<29) ||
           (std::abs(x+39)<21 && std::abs(z-6)<37))continue;
        bool clearing=false;
        for(auto p:start)clearing|=sq(x-p.x)+sq(z-p.z)<sq(11.f);
        if(clearing)continue;
        float stand=noise(x*.021f,z*.021f,1781);
        float heath=noise(x*.078f,z*.078f,97122);
        float route=std::abs(x-channel(z))-13.f;
        const float probability=(.68f+.329f*stand+.226f*heath)*fade(0,1.7f,y)*(.19f+.81f*fade(1,5,std::abs(route)));
        float yr=rnd(0,2*pi);
        const float n=rnd();
        const Vec3 at{x,y,z};
        if(n<probability) {
            const float r=rnd();
            Growth kind=r<.32f?Growth::Cedar:r<.60f?Growth::Pine:r<.93f?Growth::Fir:Growth::Snag;
            const float scale=rnd(.49f,1.17f)*(1+.28f*stand);
            const float radius=scale*(kind==Growth::Cedar?.369f:kind==Growth::Snag?.25f:.292f);
            place(s,{at,yr,scale,kind});
            attach(s,{{x-radius,y-1,z-radius},{x+radius,y+13*scale,z+radius}});
        } else if(rnd()<.36f || y>29) {
            const float scale=rnd(.49f,1.78f);
            place(s,{at,yr,scale,Growth::Boulder});
            const float r=.776f*scale;
            attach(s,{{x-r,y-1,z-r},{x+r,y+1.06f*scale,z+r}});
        }
    }
    for(int j=-400;j<400;j+=3)for(int i=-300;i<300;i+=3) {
        const float x=i+rnd(0,3),z=j+rnd(0,3),y=s.soil(x,z);
        if(y<.35f || (std::abs(x-3)<19 && std::abs(z+2)<26) ||
           (std::abs(x+40)<18 && std::abs(z-6)<35))continue;
        bool clearing=false;
        for(auto p:start)clearing|=sq(x-p.x)+sq(z-p.z)<sq(6.f);
        if(clearing)continue;
        const float brush=noise(x*.065f,z*.065f,1773);
        if(rnd()>.679f+.362f*brush)continue;
        const auto kind=y<1.05f?Growth::Grass:brush>.23f?Growth::Brush:rnd()<.69f?Growth::Fern:Growth::Grass;
        place(s,{{x,y,z},rnd(0,pi*2),rnd(.622f,1.383f),kind});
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
    for(int zone=0;zone<50;++zone)for(int i=0;i<2;++i) {
        bool placed=false;
        for(int k=0;k<1024&&!placed;++k) {
            const bool core=zone>=40;
            const float d=core?dice(6,44):zone<29?dice(55,293):dice(68,325);
            float z=(i?-d:d)-2;
            float x=core?dice(-54,58):zone<17?channel(z)+dice(-33,33):dice(-227,227);
            if(core && x<20 && x>-61 && d<30)continue;
            Vec3 p{x,s.elevation(x,z),z};
            if(p.y<.67f || !s.open(p,1.31f))continue;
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
}
} // namespace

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
    for(int i=0;i<2;++i) {
        Vec3 p=start[i];
        p.y=s.elevation(p.x,p.z);
        w.spawns[i]={p,i?-2.93f:.226f};
        p.z+=i?-3.6f:3.6f;
        s.camps[i]=p;
    }
    grow(s);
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
            if(i>=6 && std::abs(p.z+2)>44.f)continue;
            s.dens[i]=p;
            break;
        }
        if(s.dens[i].y<.7f)throw std::runtime_error("Shorebear outside the island");
    }
    for(int j=0;j<I::nz-1;++j)for(int i=0;i<I::nx-1;++i) {
        const float x=I::minX+(i+.5f)*I::spacing,z=I::minZ+(j+.5f)*I::spacing;
        const auto y=s.elevation(x,z);
        if(y>.75f)s.dryArea+=I::spacing*I::spacing;
        if(s.open({x,y,z},.32f))s.usableArea+=I::spacing*I::spacing;
    }
    // Include the actual land survey in the gameplay identifier. A station
    // client can't join this session even with matching graphics assets.
    auto stamp=[&](float f){w.mapId^=std::bit_cast<unsigned>(f);w.mapId*=1099511628211ull;};
    for(float v:s.ground)stamp(v);
    for(auto p:s.dens){stamp(p.x);stamp(p.z);}
    for(auto p:s.caches){stamp(p.feet.x);stamp(p.feet.z);stamp(float(p.type));stamp(float(p.amount));}
    for(auto& b:s.trunks){stamp(b.lo.x);stamp(b.lo.z);stamp(b.hi.x);stamp(b.hi.y);stamp(b.hi.z);}
    for(auto p:w.spawns){stamp(p.feet.x);stamp(p.feet.z);stamp(p.yaw);}
    w.land=std::move(island);
}
} // namespace undertow
