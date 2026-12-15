#pragma once
#include "undertow/content.hpp"
#include "undertow/island.hpp"
#include "undertow/cascade.hpp"
#include <glm/vec3.hpp>
#include <glm/geometric.hpp>
#include <glm/common.hpp>
#include <algorithm>
#include <cmath>

namespace undertow::woodland {
// Store distance above the channel in metres and fade at the outer
// bank. The forest material follows the survey up to the headwaters.
inline Vertex bedrock(glm::vec3 p,glm::vec3 n,unsigned color) {
    Vertex v{{p.x,p.y,p.z},{n.x,n.y,n.z},color,64};
    if(p.x>=-128.f&&p.x<44.f&&p.z>47.f&&p.z<98.f) {
        const auto [mid,level,half]=Island::runoff(p.x);
        const float shore=1.f-glm::smoothstep(half+1.19f,half+5.5f,std::abs(p.z-mid));
        v.uv={std::uint16_t(std::clamp(.5f+.25f*(p.y-level),0.f,1.f)*65535.f),std::uint16_t(shore*65535.f)};
    }
    return v;
}

// A continuous face between lip and pool. Cut the inaccessible cliff
// into shelves along two crossing fractures, tapering exactly to the
// original survey along all four borders and at the water's edge.
struct Gorge {
    static constexpr int west=-160,east=-108,south=38,north=106;
    static bool replaces(int x,int z){return x>=west&&x<east&&z>=south&&z<north;}
    static float field(float x,float y) {
        int i=int(std::floor(x)),j=int(std::floor(y));
        float u=x-i,v=y-j;
        auto at=[](int a,int b){
            unsigned n=unsigned(a)*73856093u+unsigned(b)*19349663u;
            n^=n>>16;n*=0x7feb352d;n^=n>>15;n*=0x846ca68b;n^=n>>16;
            return float(n>>8)*(1.f/8388608.f)-1.f;
        };
        return std::lerp(std::lerp(at(i,j),at(i+1,j),u),std::lerp(at(i,j+1),at(i+1,j+1),u),v);
    }
    // Clearance from the nearest walkable survey cell. Keep decorative
    // relief within the solid part of the cliff, including inside corners.
    static float inset(const Island& land,float x,float z) {
        constexpr int grid=Island::spacing;
        float gap=grid;
        const float cx=grid*std::floor(x/grid),cz=grid*std::floor(z/grid);
        for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++) {
            float a=cx+grid*(i+.5f),b=cz+grid*(j+.5f);
            if(land.cliff(a,b))continue;
            const float dx=std::max(0.f,std::abs(a-x)-grid*.5f);
            const float dz=std::max(0.f,std::abs(b-z)-grid*.5f);
            gap=std::min(gap,std::sqrt(dx*dx+dz*dz));
        }
        return gap;
    }
    static glm::vec3 sample(const Island& land,float x,float z) {
        float h=land.soil(x,z);
        const float river=cascade::influence(x,z);
        h=std::lerp(h,cascade::bed(x,z),river);
        float fade=glm::smoothstep(0.f,2.5f,std::min({x-west,east-x,z-south,north-z}));
        // Extend the weathered rock all the way to the splash line. Only
        // displace the inaccessible face, never a walkable piece of bank.
        float spill=1.f-glm::smoothstep(-128.f,-124.f,x);
        float head=glm::smoothstep(40.09f,42.62f,h);
        float flank=glm::smoothstep(6.42f,9.42f,std::abs(z-72.f));
        float incline=std::hypot(land.soil(x+.48f,z)-land.soil(x-.48f,z),
                                 land.soil(x,z+.48f)-land.soil(x,z-.48f));
        const float room=glm::smoothstep(0.f,.72f,inset(land,x,z));
        float rough=flank*glm::smoothstep(.52f,1.47f,incline)*room;
        float shoulderBlend=rough*(1.f-spill)*fade*head;
        if(shoulderBlend>0.f) {
            const float rounded=.25f*(land.soil(x-.757f,z)+land.soil(x+.757f,z)+
                                      land.soil(x,z-.757f)+land.soil(x,z+.757f));
            h+=shoulderBlend*(rounded-h);
        }
        fade*=head*std::max(spill*room,rough);
        const float bank=glm::smoothstep(6.7f,12.1f,std::abs(z-72.f));
        fade*=std::lerp(.035f+.965f*bank,1.f,1.f-river);
        float a=z+.209f*h+.736f*field(.143f*z,.163f*h),b=h-.274f*z+.52f*field(z*.218f,h*.136f);
        float column=field(.33f*a,.072f*b);
        float fluting=1.f-std::abs(field(a*.77f,b*.112f));
        float ledge=field(.231f*a,.487f*b);
        float grain=field(.97f*a,1.43f*b);
        float block=.772f*column+.47f*fluting+.286f*ledge+.116f*grain;
        float shoulder=1.19f+1.45f*field(z*.089f,h*.062f)+.719f*field(z*.162f,h*.039f);
        float split=glm::smoothstep(-.218f,.071f,column+.46f*ledge);
        float stone=std::clamp(shoulder+block+split*.482f,-.51f,3.9f);
        float cut=fade;
        float offset=std::min(std::max(0.f,-126.48f-x),stone);
        offset+=rough*(1.f-spill)*(.31f*column+.19f*ledge+.092f*grain);
        float spur=shoulderBlend*(.336f*column+.172f*ledge+.151f*split+.081f*grain);
        return glm::vec3(x+offset*cut,h+cut*(.357f*ledge+.157f*grain+.262f*split),
                                z+cut*(.122f*column+.052f*grain)+(z>72?-spur:spur));
    }
    // Pieces broken out of the two major rock planes. They overlap the
    // face itself, including the narrow teeth that split each overflow.
    struct Fragment {glm::vec3 root,span;float yaw;unsigned seed;};
    static std::vector<Fragment> fragments(const Island& land) {
        std::vector<Fragment> stones;
        unsigned state=149817;
        auto rnd=[&](){state=state*1664525u+1013904223u;return float(state>>8)/16777216.f;};
        auto place=[&](float x,float z,float size,float lift,float stretch) {
            const auto anchor=sample(land,x,z);
            if(anchor.y<40.56f)return;
            const float yaw=.87f*rnd()-.4f;
            if(!land.cliff(anchor.x,anchor.z))return;
            const float gap=inset(land,anchor.x,anchor.z);
            if(gap<1.99f) {
                const float fit=std::min(1.f,(gap+.127f)/(1.43f*size*std::max(1.f,stretch)));
                size*=fit;
                lift*=fit;
                if(size<.146f)return;
            }
            stones.push_back({anchor,{size,lift,size*stretch},yaw,state});
        };
        for(int j=0;j<375;++j) {
            float x=-151.f+rnd()*23.75f,z=40.f+rnd()*64;
            if(!land.cliff(x,z)||std::abs(z-72)<8.31f)continue;
            float w=.39f+rnd()*1.59f;
            const float h=w*(.449f+rnd()*1.414f);
            place(x,z,w,h,.81f+.69f*rnd());
        }
        for(const auto& d:cascade::drops) {
            for(int sign:{-1,1})for(int j=0;j<11;++j) {
                const float x=d.lip.x-.88f+rnd()*2.91f;
                const float z=d.lip.z+sign*(d.half+.19f+rnd()*4.39f);
                const float width=.48f+rnd()*1.46f;
                const float h=width*(.61f+.79f*rnd());
                place(x,z,width,h,.69f+.82f*rnd());
            }
            const float split=d.lip.z+d.half*d.split;
            // A shallow sill at the head and a jointed apron below.
            // Only the lower spillway is divided across its full depth.
            if(d.half>5.f) {
                place(d.lip.x-.39f,split+.28f,1.33f,.51f,.77f);
                place(d.lip.x+.82f,split+.159f,1.47f,3.1f,.87f);
                place(d.lip.x+1.31f,split-.497f,1.3f,3.89f,1.27f);
                place(d.lip.x+1.78f,split-.89f,1.59f,2.82f,.96f);
                place(d.lip.x+.96f,d.lip.z-.82f*d.half,1.23f,2.61f,.733f);
            } else if(d.split>0.f) {
                const float rim=d.lip.x+cascade::lipOffset(split);
                place(rim-.227f,split+.146f,.91f,.884f,.967f);
                place(rim+.475f,split+.453f,1.24f,2.39f,.89f);
                place(rim+1.34f,split+1.12f,1.55f,4.34f,1.106f);
            } else {
                place(d.lip.x+.74f,split,1.2f,1.9f,.79f);
            }
        }
        // Long banks below the stepped channel have broad planes of bare
        // survey rock. Buttress them with broken talus, embedded only in
        // steep ground, leaving both walkable banks and the race clear.
        for(int j=0;j<673;++j) {
            const float side=(j&1)?1.f:-1.f;
            const float x=-130.41f+rnd()*18.15f;
            const float z=72.f+side*(8.67f+13.93f*rnd());
            if(!land.cliff(x,z))continue;
            const float height=land.soil(x,z);
            if(height<40.67f || height>64.f)continue;
            const float ridge=field(x*.221f,z*.148f);
            const float size=.26f+(.62f+1.18f*rnd())*(.37f+.42f*ridge+.21f*rnd());
            const float stretch=.63f+.66f*rnd();
            const float h=size*(.54f+1.13f*rnd());
            place(x,z,size,h,stretch);
        }
        // Rockfall along the toe of the wall. The pieces are rounder and
        // less regularly tilted than the exposed bedding above them.
        for(int j=0;j<393;++j) {
            const float x=-127.5f+rnd()*12.7f;
            const float z=72.f+((j&1)?1.f:-1.f)*(6.53f+9.41f*rnd());
            if(!land.cliff(x,z)||land.soil(x,z)>45.22f)continue;
            const float size=.219f+.757f*rnd();
            const float h=size*(.311f+.83f*rnd());
            place(x,z,size,h,.75f+.43f*rnd());
        }
        // The broken wall behind the last curtain is visible from inside
        // the spray. Fit narrow basalt ribs into that face, below the lip.
        const auto& foot=cascade::drops.back();
        for(int i=0;i<78;++i) {
            const float z=foot.lip.z+foot.half*(2.1f*rnd()-1.05f);
            const float x=foot.lip.x+cascade::lipOffset(z)+.47f+.816f*rnd();
            const float size=.287f+.724f*rnd();
            const float height=size*(.68f+.92f*rnd());
            place(x,z,size,height,.64f+.51f*rnd());
        }
        return stones;
    }
    static void stack(Scene& scene,const Fragment& f,std::vector<std::uint32_t>& ids,const Plant* river=nullptr) {
        using glm::vec3;
        constexpr unsigned steps=13,layers=6;
        unsigned state=f.seed;
        auto rnd=[&](){state=state*1664525u+1013904223u;return float(state>>8)/16777216.f;};
        float ca=std::cos(f.yaw),sa=std::sin(f.yaw);
        const auto start=std::uint32_t(scene.vertices.size());
        std::array<vec3,steps*layers> ring;
        const float skew=rnd()*.382f-.14f;
        const bool talus=f.root.x> -126.3f;
        const float embed=talus?.19f*f.span.x:std::min(1.82f,.37f+.66f*f.span.y);
        const bool broken=!river&&f.root.x>-132.f&&f.root.y<65.f;
        const float dip=talus?rnd()*.7f-.35f:.261f;
        const float pitch=talus?rnd()*.51f-.255f:-.174f;
        const float wear=broken?rnd():0.f;
        const float joint=broken?rnd()*.7f-.35f:0.f;
        const float lean=broken?rnd()*.5f-.25f:0.f;
        for(unsigned j=0;j<steps;++j) {
            float a=(j+rnd()*.39f)*(6.2831853f/steps);
            float x=std::cos(a),z=std::sin(a);
            float r=(.831f+.268f*rnd())/std::pow(x*x*x*x+z*z*z*z,.23f);
            for(unsigned i=0;i<layers;++i) {
                float h=std::array{-1.53f,-.85f,.34f,.727f,.882f,1.f}[i]+.149f*(rnd()-.5f);
                float w=std::array{.81f,.952f,1.f,.918f,.764f,.31f}[i]*r*(.89f+.18f*rnd());
                float u=f.span.x*(x*w+h*skew),v=f.span.z*(z*w+h*.06f);
                // The toe has collapsed into overlapping splinters. Keep
                // the buried part broad and taper the exposed joint.
                float top=h+dip*x+pitch*z;
                if(broken) {
                    float face=glm::smoothstep(-.41f,.91f,h);
                    u*=1.f-.37f*wear*face;
                    v+=face*f.span.z*lean;
                    top+=face*(.416f*(wear-.47f)+joint*z+.173f*std::abs(x));
                }
                auto p=f.root+vec3(ca*u+sa*v-embed*std::max(0.f,.29f-h),top*f.span.y,ca*v-sa*u);
                if(river) {
                    // Round the outside of the buttress back into the
                    // boulder's collision box without flattening its face.
                    auto inset=[](float offset,float radius) {
                        float excess=std::max(0.f,std::abs(offset)-.82f*radius);
                        return offset-std::copysign(excess*excess/(.18f*radius+excess),offset);
                    };
                    auto [rx,ry,rz]=river->base;
                    p.x=rx+inset(p.x-rx,.76f*river->scale);
                    p.z=rz+inset(p.z-rz,.76f*river->scale);
                    if(p.y>ry)p.y=ry+inset(p.y-ry,.96f*river->scale);
                }
                ring[i*steps+j]=p;
            }
        }
        for(unsigned i=0;i<layers;++i)for(unsigned j=0;j<steps;++j) {
            const auto k=i*steps+j,a=i*steps+(j+1)%steps;
            const vec3 p=ring[k],side=ring[a]-ring[i*steps+(j+steps-1)%steps];
            vec3 vertical=ring[k+(i+1<layers?steps:0)]-ring[k-(i?steps:0)];
            vec3 n=glm::normalize(glm::cross(vertical,side));
            if(i==layers-1)n=glm::normalize(n+vec3(0,2,0));
            scene.vertices.push_back({{p.x,p.y,p.z},{n.x,n.y,n.z},river?0xf7696861u:0xe45b5841u,river?4u:64u});
            unsigned u=start+k,v=start+a;
            if(i+1<layers)ids.insert(ids.end(),{u,u+steps,v,v,u+steps,v+steps});
            if(i==layers-1&&j>0&&j+1<steps)ids.insert(ids.end(),{start+i*steps,v,u});
        }
    }
    static void build(Scene& scene,const Island& land,std::vector<std::uint32_t>& ids) {
        using glm::vec3;
        // Equal subdivisions carry the original survey diagonal through
        // every walkable cell. Rectangular subcells can cut across that
        // diagonal, putting the surface above a planted foot on slopes.
        constexpr int resolution=4;
        constexpr int nx=(east-west)*resolution+1,nz=(north-south)*resolution+1;
        std::vector<vec3> rock(nx*nz);
        for(int j=0;j<nz;++j)for(int i=0;i<nx;++i)
            rock[j*nx+i]=sample(land,west+float(i)/resolution,south+float(j)/resolution);
        for(const auto& f:fragments(land))stack(scene,f,ids);
        const auto start=std::uint32_t(scene.vertices.size());
        for(int j=0;j<nz;++j)for(int i=0;i<nx;++i) {
            const int k=j*nx+i;
            vec3 p=rock[k];
            vec3 a=rock[k+(j+1<nz?nx:0)]-rock[k-(j?nx:0)];
            vec3 b=rock[k+(i+1<nx)]-rock[k-(i>0)];
            vec3 normal=glm::cross(a,b);
            normal=glm::dot(normal,normal)>.00000001f?glm::normalize(normal):vec3(1,0,0);
            scene.vertices.push_back(bedrock(p,normal,0xff5b5841u));
            if(i+1<nx&&j+1<nz) {
                auto u=start+k,v=u+std::uint32_t(nx);
                ids.insert(ids.end(),{u,v,u+1,u+1,v,v+1});
            }
        }
    }
};

// The raised creek has its own waterline. Use the same cross section
// for the visible stone, its wash and the gravel trapped in its lee.
inline bool streamStone(const Plant& p,Island::Creek& bed) {
    if(p.kind!=Growth::Boulder||p.base.x< -131||p.base.x>43||p.base.z<47||p.base.z>98)return false;
    bed=Island::runoff(p.base.x);
    return std::abs(p.base.z-bed.z)<=bed.half+1.7f && std::abs(p.base.y-bed.level)<=1.34f;
}

// Erosion leaves flattened stones in drifts, with the larger pieces at
// the water's edge. They sit on the bed itself, below the motor step.
inline void shingle(Scene& scene,const Island& land,std::vector<std::uint32_t>& ids) {
    using glm::vec3;
    std::uint32_t seed=47271;
    auto rnd=[&]() {seed=seed*1664525u+1013904223u;return (seed>>8)*(1.f/16777216.f);};
    auto pebble=[&](vec3 pos,float width,float height) {
        const float yaw=6.2831853f*rnd(),ca=std::cos(yaw),sa=std::sin(yaw);
        const float depth=width*(.53f+.38f*rnd());
        const auto first=std::uint32_t(scene.vertices.size());
        const unsigned rgb=std::array{0x726657,0x575756,0x584f42,0x716f65,0x807e6f}[unsigned(5*rnd())];
        constexpr int sides=8;
        const float tilt=(rnd()-.5f)*.56f;
        for(int ring=0;ring<4;++ring)for(int j=0;j<sides;++j) {
            const float spin=j*.78539816f+.14f*rnd();
            const float r=std::array{.79f,1.f,.76f,.34f}[ring]*(.85f+.226f*rnd());
            const float h=std::array{-1.17f,.088f,.709f,.934f}[ring];
            const float x=r*std::cos(spin),z=r*std::sin(spin);
            vec3 p{x*ca*width+z*sa*depth,height*(h+.15f*rnd()+tilt*x),z*ca*depth-x*sa*width};
            const auto n=glm::normalize(vec3{p.x/(width*width),(h+.11f)/height,p.z/(depth*depth)});
            p+=pos;
            scene.vertices.push_back({{p.x,p.y,p.z},{n.x,n.y,n.z},0xff000000u|rgb,4});
            const auto a=first+ring*sides+j,b=first+ring*sides+(j+1)%sides;
            if(ring<3)ids.insert(ids.end(),{a,a+sides,b,b,a+sides,b+sides});
            else if(j>0&&j<sides-1)ids.insert(ids.end(),{first+3*sides,b,a});
        }
    };
    for(int i=0;i<721;++i) {
        const float x=i<476?37.f-162.f*rnd():-40.f-84.f*rnd();
        const auto [z,level,half]=Island::runoff(x);
        const auto side=rnd()>.5f?1.f:-1.f;
        const float center=z+side*(i%4?half*(.72f+.73f*rnd()):half*rnd());
        const float base=.11f+.42f*rnd();
        const float reach=i%4?1.44f:.59f;
        for(int j=0;j<7;++j) {
            const float px=x+(rnd()-.5f)*2.65f,pz=center+reach*(rnd()-.5f);
            const float h=land.soil(px,pz);
            if(h>level+.85f||land.cliff(px,pz))continue;
            const float w=base*(j==0?1.13f:.16f+.82f*rnd());
            pebble({px,h-w*.19f,pz},w,std::min(.22f,w*(.31f+.45f*rnd())));
        }
    }
    // A water-worn foundation for each outcrop. The stones break off in
    // pairs on the steep reaches. Finer gravel settles behind them farther
    // down the valley. Keep deposits below the walkable step height.
    const auto beachSeed=seed;
    for(const auto& p:land.plants) {
        Island::Creek bed;
        if(!streamStone(p,bed))continue;
        const auto base=p.base;
        const float bank=(base.z-bed.z)/bed.half;
        const float ledge=1.f-glm::smoothstep(-111.f,-54.f,base.x);
        const float span=p.scale;
        // The scanned winding and the fracture direction are independent.
        // Grow short buttresses inside the surveyed solid. Water can split
        // around several faces before rejoining in the lee of the rock.
        const float direction=p.yaw+2.52f*rnd();
        const int ribs=2+int(rnd()*2.4f+ledge);
        for(int j=0;j<ribs;++j) {
            const float turn=direction+6.2831853f*(j+.34f*rnd())/ribs;
            const float offset=(.343f+.145f*rnd())*span;
            const vec3 foot(base.x+offset*std::cos(turn),base.y-.051f*span,base.z+offset*std::sin(turn));
            const float height=(.363f+.271f*rnd()+.079f*ledge)*span;
            const float width=(.246f+.168f*rnd())*span;
            const vec3 shape(width,height,span*(.182f+.166f*rnd()));
            Gorge::stack(scene,{foot,shape,direction+.53f*rnd(),seed},ids,&p);
        }
        const int pieces=int(7.f+4.f*rnd()+4.f*ledge);
        for(int j=0;j<pieces;++j) {
            const float drift=j<6?0.f:rnd()*rnd();
            const float yaw=6.2831853f*rnd();
            const float offset=(.39f+.44f*rnd())*span;
            const float x=base.x+std::cos(yaw)*offset+drift*(.94f+1.41f*span);
            const float z=base.z+std::sin(yaw)*offset+drift*bank*.43f;
            const float y=land.soil(x,z);
            const float width=(j<6?.29f+.39f*rnd():.053f+.23f*rnd())*std::min(1.3f,span);
            const float h=std::min(.195f,width*(.34f+.23f*rnd()+.19f*ledge));
            if(y+h<bed.level-.46f||width<.036f||land.cliff(x,z))continue;
            pebble({x,y-.21f*h,z},width,h);
        }
    }
    seed=beachSeed;
    // Follow the low-tide contour with patches of smooth beach stones.
    // Gaps leave black gravel exposed at the ends of each drift. Keep
    // this litter below step height. Larger erratics are in the survey.
    using L=Island;
    for(int j=1;j<L::nz-2;++j)for(int i=1;i<L::nx-2;++i) {
        const auto* sample=&land.ground[j*L::nx+i];
        const float x=L::minX+i*L::spacing,z=L::minZ+j*L::spacing;
        if(std::max(std::abs(x),std::abs(z))<49.f)continue;
        for(int edge:{1,L::nx}) {
            if((sample[0]<.35f)==(sample[edge]<.35f))continue;
            const float t=(.35f-sample[0])/(sample[edge]-sample[0]);
            const float mx=x+(edge==1?t*L::spacing:0.f),mz=z+(edge==1?0.f:t*L::spacing);
            const float drift=.53f+.33f*std::sin(.337f*mx+.162f*mz)+.315f*std::cos(.614f*mz-.076f*mx);
            if(rnd()>.24f+.49f*drift)continue;
            const float base=.106f+.42f*rnd()*drift;
            for(int n=0;n<7;++n) {
                const float px=mx+(rnd()-.5f)*3.63f,pz=mz+(rnd()-.5f)*3.63f;
                const float w=base*(n==0?1.11f:.097f+.785f*rnd());
                const float h=land.soil(px,pz);
                if(w<.043f||h<-.19f||h>1.12f)continue;
                pebble({px,h-.17f*w,pz},w,std::min(.312f,w*(.4f+.442f*rnd())));
            }
        }
    }
}

// A falling jet pushes water down under its centre line. A little
// farther out the recirculating water rises. Use the same foot, tooth
// and lateral channel as the airborne parcels, even on the upper shelves.
inline float aeration(const cascade::Drop& d,float x,float z) {
    const float along=(z-d.foot.z)/(d.half+.54f);
    if(std::abs(along)>1.63f||std::abs(x-d.foot.x)>7.41f)return 0;
    const float lip=d.lip.z+along*d.half;
    const float flow=.62f*std::sin(1.69f*lip-.74f*d.lip.x)+
        .28f*std::sin(3.37f*lip+d.lip.z)+.10f*std::sin(5.8f*lip);
    const float channel=.47f*std::sin(2.58f*lip+d.lip.x)+.313f*std::sin(5.5f*lip)+
                         .217f*std::sin(10.31f*lip);
    const float speed=.945f-.15f*along*along+.12f*std::sin(7.31f*along)+
                      .294f*(.51f*flow+.36f*channel);
    const float center=d.lip.x+cascade::lipOffset(lip)+(d.foot.x-d.lip.x)*speed;
    const float dx=x-center;
    const float thickness=dx<0?1.12f:2.52f;
    const float eddy=std::exp(-dx*dx/(thickness*thickness));
    const float split=glm::smoothstep(.056f,.221f,std::abs(along-d.split));
    const float fringe=1.f-glm::smoothstep(.79f,1.36f,std::abs(along));
    return fringe*(.53f+.47f*split)*eddy;
}

// Marry the top of the flow to its bed. Store precomputed surface
// speed, transverse deflection, entrained air and bank clearance on
// the stream vertices. They are shared by the current and the wake.
inline void rapids(Scene& scene,const Island& land,std::vector<std::uint32_t>& ids) {
    using glm::vec3;
    constexpr int length=1275,across=64;
    const auto start=std::uint32_t(scene.vertices.size());
    struct Bar {float x,z,r,crest;};
    std::vector<Bar> bars;
    for(const auto& p:land.plants) {
        Island::Creek bed;
        if(!streamStone(p,bed))continue;
        bars.push_back({p.base.x,p.base.z-bed.z,p.scale*.826f,p.base.y-bed.level+.948f*p.scale});
    }
    auto byte=[](float x){return unsigned(std::clamp(x*255.f+.5f,0.f,255.f));};
    auto sq=[](float a){return a*a;};
    for(int i=0;i<=length;++i) {
        const float t=float(i)/length,x=-128.f+170.f*t;
        const auto [mid,y,half]=Island::runoff(x);
        const auto slope=Island::runoff(x-.5f).level-Island::runoff(x+.5f).level;
        const float fast=std::clamp(.11f+1.69f*slope,.07f,1.f);
        const float pool=1.f-glm::smoothstep(-118.f,-108.f,x);
        for(int j=0;j<=across;++j) {
            const float u=float(j)/across,side=u*2-1,offset=(half+1.15f)*side,z=mid+offset;
            const float gap=y-land.soil(x,z);
            const float clear=glm::smoothstep(-.02f,.276f,gap);
            const float jet=std::sin(x*1.74f+.58f*std::sin(z*1.4f)+.82f*offset);
            const float step=std::sin(x*3.84f+1.49f*jet+1.24f*std::sin(z*.78f-x*.36f));
            float crest=std::max(0.f,step-.26f)*std::max(0.f,jet+.37f);
            float foam=crest*(.334f+fast*.589f),turn=.0f;
            float rise=(.061f*jet+.024f*step+.065f*crest-.018f)*fast;
            float speed=(.29f+.61f*fast)*(1-.353f*side*side)*(.49f+.51f*clear);
            for(const auto& bar:bars) {
                const float dx=(x-bar.x)/bar.r;
                if(dx< -2.4f||dx>6.8f)continue;
                const float dz=(offset-bar.z)/bar.r;
                if(std::abs(dz)>3.7f)continue;
                const float wet=glm::smoothstep(-.23f,.19f,bar.crest);
                const float r=std::sqrt(dx*dx+dz*dz);
                const float bow=std::exp(-sq((r-1.02f)*2.79f))*(1.f-glm::smoothstep(-.88f,.96f,dx));
                const float tail=std::max(0.f,dx);
                const float breakline=std::abs(dz)-(.8f+.32f*tail);
                const float wake=std::exp(-sq(breakline*2.7f)-tail*.45f)*glm::smoothstep(-.41f,.67f,dx);
                const float eddy=std::exp(-sq(dz*1.17f)-sq((dx-1.3f)*.68f));
                rise+=wet*(.132f*bow+.061f*wake-.093f*eddy);
                turn+=wet*dz*std::exp(-sq(r-.8f)*1.47f)*(.81f-.55f*dx);
                foam+=wet*(.98f*bow+1.06f*wake+.872f*eddy);
                speed+=wet*(.395f*wake-.69f*eddy);
            }
            const float boil=pool*aeration(cascade::drops.back(),x,z);
            float surge=boil*(1.f-boil);
            rise+=.262f*surge-.126f*boil+.052f*boil*jet;
            foam+=.357f*boil+.747f*surge+.149f*pool*std::exp(-sq((x+120.f)*.178f));
            turn+=.83f*boil*std::sin(1.67f*z+.73f*x);
            speed+=.63f*boil+.78f*surge;
            // Let the last samples roll under the dry bank instead of
            // exposing the long straight boundary of the water mesh.
            const float bury=glm::smoothstep(.942f,1.f,std::abs(side))*std::max(0.f,gap+.082f);
            const float top=y+std::clamp(rise,-.139f,.174f)*clear-.047f*side*side-bury;
            const auto packed=(byte(clear)<<24)|(byte(speed)<<16)|(byte(.5f+.5f*turn)<<8)|byte(foam);
            Vertex v{{x,top,z},{0,1,0},packed,65};
            v.uv={std::uint16_t(u*65535.f),std::uint16_t(boil*65535.f)};
            scene.vertices.push_back(v);
            const auto a=start+i*(across+1)+j;
            if(i<length&&j<across) {
                const auto b=a+across+1;
                ids.insert(ids.end(),{a,a+1,b,b,a+1,b+1});
            }
        }
    }
    auto at=[&](int i,int j) {
        const auto& v=scene.vertices[start+std::clamp(i,0,length)*(across+1)+std::clamp(j,0,across)].position;
        return vec3(v.x,v.y,v.z);
    };
    for(int i=0;i<=length;++i)for(int j=0;j<=across;++j) {
        auto n=glm::normalize(glm::cross(at(i,j+1)-at(i,j-1),at(i+1,j)-at(i-1,j)));
        scene.vertices[start+i*(across+1)+j].normal={n.x,n.y,n.z};
    }
}

// Carry the downstream coordinate continuously through turns. The strip
// draws over a copy of the terrain so submerged stones remain visible.
inline void streams(Scene& scene,const Island& land,std::vector<std::uint32_t>& ids) {
    using glm::vec3;
    auto strip=[&](unsigned kind,int length,int across,auto point) {
        const auto start=std::uint32_t(scene.vertices.size());
        for(int i=0;i<=length;++i)for(int j=0;j<=across;++j) {
            const float t=float(i)/length,u=float(j)/across;
            const auto p=point(t,u);
            const auto lateral=point(t,u+.001f)-point(t,u-.001f);
            const auto motion=point(t+.0003f,u)-point(t-.0003f,u);
            const auto n=glm::normalize(glm::cross(lateral,motion));
            const auto a=start+i*(across+1)+j;
            const int shelf=int(kind)-66;
            const float boil=shelf?aeration(cascade::drops[shelf-1],p.x,p.z):0.f;
            const auto& d=cascade::drops[shelf];
            const float lip=glm::smoothstep(d.lip.x-1.41f,d.lip.x,p.x);
            const float spill=1.f-glm::smoothstep(.89f,1.f,std::abs(u*2.f-1.f));
            const float diversion=(u*2.f-1.f-d.split)*d.half;
            const float deflection=std::clamp(.5f+.34f*diversion*std::exp(-diversion*diversion)+
                                          .141f*std::sin(p.z*1.41f+p.x*.871f),0.f,1.f);
            const auto packed=(unsigned(255*spill)<<24)|(unsigned(127+117*lip)<<16)|
                              (unsigned(255*deflection)<<8)|unsigned(32+93*lip+110*boil);
            Vertex v{{p.x,p.y,p.z},{n.x,n.y,n.z},packed,kind};
            v.uv={std::uint16_t(u*65535.f),std::uint16_t(boil*65535.f)};
            scene.vertices.push_back(v);
            if(i<length&&j<across) {
                const auto b=a+across+1;
                ids.insert(ids.end(),{a,a+1,b,b,a+1,b+1});
            }
        }
    };
    rapids(scene,land,ids);
    for(int i=0;i<int(cascade::drops.size());++i) {
        const auto& d=cascade::drops[i];
        // Feed the next pool from the foot of the preceding drop.
        // Above the impact, taper its lateral edges into the back wall.
        const float start=i?cascade::drops[i-1].lip.x+.694f:-153.84f;
        strip(66+i,68,78,[=](float t,float u) {
            const float x=std::lerp(start,d.lip.x+.274f,t);
            const float reach=1.18f-1.134f*glm::smoothstep(d.lip.x-.38f,d.lip.x+.172f,x);
            const float z=cascade::center(x,i)+(2*u-1)*(cascade::width(x,i)+reach);
            const float curl=glm::smoothstep(d.lip.x-.95f,d.lip.x-.12f,x);
            const float bend=cascade::lipOffset(z)*curl;
            const float lip=std::max(0.f,x-d.lip.x);
            const float feed=i?.037f:.097f;
            const float bury=(i?1.f:0.f)*(1.f-glm::smoothstep(start,start+1.82f,x))*
                glm::smoothstep(.81f,1.f,std::abs(2*u-1))*1.82f;
            const float y=d.lip.y+feed*std::max(0.f,d.lip.x-x)-.306f*lip-.424f*lip*lip-bury;
            return vec3(x+bend,y+.043f*std::sin(x*2.31f+z*5.78f),z);
        });
    }
}
} // namespace undertow::woodland
