#pragma once
#include "visibility.hpp"
#include "runoff.hpp"
#include "undertow/island.hpp"
#include <cstdint>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

namespace undertow::woodland {
using glm::vec3;
using glm::vec4;
inline void survey(Scene& scene,const World& w) {
    if(!w.land)return;
    const auto& l=*w.land;
    using I=Island;
    // Leave the station, its ramp and upper beacon intact. Replace only
    // the unreachable apron scenery with traversable, shared triangles.
    auto& site=scene.draws[Station];
    const auto old=std::uint32_t(scene.vertices.size());
    scene.vertices.reserve(old+l.ground.size());
    constexpr int gap=I::spacing;
    for(int j=0;j<I::nz;++j)for(int i=0;i<I::nx;++i) {
        const float x=i*gap+I::minX,z=j*gap+I::minZ;
        const float h=l.ground[std::size_t(j*I::nx+i)];
        const auto n=glm::normalize(vec3(l.soil(x-gap,z)-l.soil(x+gap,z),
                                 2*gap,l.soil(x,z-gap)-l.soil(x,z+gap)));
        const auto light=unsigned(std::round(255.f-127.f*l.canopy({x,h,z})));
        scene.vertices.push_back({{x,h,z},{n.x,n.y,n.z},(light<<24)|0x5b5841u,64});
    }
    std::vector<std::uint32_t> next;
    next.reserve(scene.stationCore+(I::nx-1)*(I::nz-1)*6+scene.indices.size()-site.count);
    next.insert(next.end(),scene.indices.begin(),scene.indices.begin()+scene.stationCore);
    for(int j=0;j<I::nz-1;++j)for(int i=0;i<I::nx-1;++i) {
        auto a=old+std::uint32_t(j*I::nx+i);
        next.insert(next.end(),{a,a+I::nx,a+1,a+1,a+I::nx,a+I::nx+1});
    }
    shingle(scene,l,next);
    const auto count=std::uint32_t(next.size());
    next.insert(next.end(),scene.indices.begin()+site.count,scene.indices.end());
    for(std::size_t i=1;i<AssetCount;++i)scene.draws[i].first=scene.draws[i].first-site.count+count;
    site.count=count;
    // Append after the packed assets, outside the opaque and shadow batches.
    scene.tributary.first=std::uint32_t(next.size());
    streams(scene,next);
    scene.tributary.count=std::uint32_t(next.size())-scene.tributary.first;
    scene.indices.swap(next);
}
template<class Draw>
void animal(const Island& island,const Shorebear& bear,float clock,Draw&& draw) {
    auto root=xyz(bear.feet);
    const auto yaw=-bear.yaw;
    const vec3 axis(std::sin(bear.yaw),0,-std::cos(bear.yaw));
    const vec3 side(std::cos(bear.yaw),0,std::sin(bear.yaw));
    const bool up=bear.health>0;
    auto slope=[&](vec3 dir,float reach){
        const vec3 back=root-dir*reach,front=root+dir*reach;
        return std::atan2(island.elevation(front.x,front.z)-island.elevation(back.x,back.z),2*reach);
    };
    const float along=std::clamp(slope(axis,.629f),-.618f,.618f);
    const float across=std::clamp(slope(side,.38f),-.45f,.45f);
    const float wave=up?bear.stride:0.f;
    const float lurch=bear.warn?std::sin(3.141593f*bear.warn/41.f):
                      bear.rest>61?-.67f*std::sin((bear.rest-61)*.15708f):0;
    const float hurt=std::sin(bear.recoil*.2244f);
    const float breath=up?.0072f*std::sin(clock*2.64f+root.z):0;
    const float stoop=up&&bear.bound?.177f:0;
    const float fall=up?0.f:1.f-glm::smoothstep(.0f,14.f,float(bear.recoil));
    auto base=glm::rotate(glm::translate(glm::mat4(1.f),root),yaw,vec3(0,1,0));
    base=glm::rotate(base,along,vec3(1,0,0));
    base=glm::rotate(base,across,vec3(0,0,1));
    base=glm::translate(base,vec3(0,breath+.025f*std::cos(wave*2)-stoop-.452f*fall,0));
    auto pivot=[](glm::mat4 m,vec3 at,float a,vec3 axis){
        return glm::translate(glm::rotate(glm::translate(m,at),a,axis),-at);
    };
    base=pivot(base,{0,.815f,0},fall*1.391f+.053f*hurt+.017f*std::sin(wave),{0,0,1});
    auto torso=pivot(base,{0,.84f,0},.066f*lurch-.048f*hurt,{1,0,0});
    draw(BearBody,torso);
    auto head=pivot(torso,{0,.883f,-.683f},.196f*lurch+.16f*hurt+.041f*std::sin(wave*2)-.07f,{1,0,0});
    head=pivot(head,{0,.883f,-.683f},.07f*std::cos(wave)+.044f*std::sin(clock*1.28f),{0,1,0});
    draw(BearHead,head);
    const float pant=up?.021f+.015f*std::sin(clock*4.78f+root.z*.64f):.083f;
    const float gape=pant+.622f*glm::smoothstep(.026f,.98f,lurch)+.11f*hurt;
    draw(BearJaw,pivot(head,{0,.777f,-1.072f},-gape,{1,0,0}));
    // Follow the ground at each paw, not just the centre of the animal.
    // Opposite knee and wrist rotations keep the pads flat in stance.
    // The rigid upper joint advances by the amount lost to lower flexion.
    const float walk=up&&!bear.bound&&!bear.warn&&bear.rest<=55?1.f:0.f;
    for(unsigned j=0;j<4;++j) {
        const bool fore=j<2;
        const float sign=(j%2)?1.f:-1.f;
        const vec3 hinge=fore?vec3(.205f*sign,.865f,-.464f):vec3(.194f*sign,.863f,.602f);
        const vec3 elbow=fore?vec3(hinge.x,.531f,-.380f):vec3(hinge.x,.55f,.528f);
        const vec3 wrist=fore?vec3(hinge.x,.16f,-.514f):vec3(hinge.x,.186f,.687f);
        const vec3 pad=fore?vec3(hinge.x,0,-.573f):vec3(hinge.x,0,.618f);
        const float a=wave+(fore?0.f:2.57f)+(j%2?3.141593f:0.f);
        const float forward=std::sin(a);
        const float swing=walk*std::max(0.f,std::cos(a));
        const float flex=fore?.39f:-.47f;
        const float knee=flex*swing+.08f*forward*walk;
        const float arc=walk*(.351f*forward-.036f*forward*forward*forward)-.49f*knee+
                        (fore?.083f*lurch:-.026f*lurch);
        const float toe=-arc-knee-.42f*swing*(1.f-forward);
        auto leg=pivot(base,hinge,arc,{1,0,0});
        if(up) {
            const auto ankle=pivot(pivot(leg,elbow,knee,{1,0,0}),wrist,toe,{1,0,0});
            const vec3 foot=vec3(ankle*vec4(pad,1));
            float floor=island.elevation(foot.x,foot.z);
            const float lift=(fore?.135f:.108f)*swing;
            // Limit correction at breakwaters and on the edges of ledges.
            leg[3].y+=std::clamp(floor+lift-.008f-foot.y,-.185f,.199f);
        }
        draw(Asset(BearFL+j),leg,knee,toe);
    }
}
struct Planted {vec4 root,turn,grade{};};
static_assert(sizeof(Planted)==48);
inline constexpr std::size_t capacity=65536;
// One compact transform per visible instance, gathered into a few draws.
// Nothing is duplicated in the landscape file or rebuilt as a tree moves
// across the near, middle and distant detail ranges.
struct Stands {
    std::array<std::vector<Planted>,Tuft-Fir0B+2> lists;
    static bool foliage(Asset a) {
        return (a<=Pine2N && (int(a)-int(Fir0B))%2!=0) || (a>=BrackenA&&a<=BrushB);
    }
    void collect(const Island& island,const Frustum& fr,vec3 eye,bool reflected,bool shadow,bool overview) {
        for(auto& l:lists)l.clear();
        auto add=[&](Asset id,Planted p){lists[id-Fir0B].push_back(p);};
        // Four signed local slopes keep opposite sides of a root ball or a
        // grass clump on the ground even at the crown of a narrow ridge.
        auto grades=[&](vec3 point,float span) {
            auto rise=[&](float x,float z) {
                return (island.elevation(point.x+x*span,point.z+z*span)-point.y)/span;
            };
            return vec4(rise(1,0),rise(0,1),rise(-1,0),rise(0,-1));
        };
        for(int j=0;j<Island::cz;++j)for(int i=0;i<Island::cx;++i) {
            const auto& cell=island.grid[j*Island::cx+i];
            if(cell.plants.empty())continue;
            const vec3 center((i+.5f)*Island::chunk+Island::minX,(cell.high+cell.low)*.5f,
                              (j+.5f)*Island::chunk+Island::minZ);
            const vec3 delta=center-eye;
            const float flat=delta.x*delta.x+delta.z*delta.z;
            const float radius=overview?990.f:reflected?130.f:shadow?135.f:337.f;
            if(flat>radius*radius || !fr.sees(center,{14.f,(cell.high-cell.low)*.5f,14.f}))continue;
            for(auto id:cell.plants) {
                const auto& p=island.plants[id];
                const vec3 at(p.base.x,p.base.y,p.base.z);
                const float r=glm::length(at-eye),s=p.scale;
                const bool tree=p.kind<=Growth::Snag;
                const bool rock=p.kind==Growth::Boulder;
                const float scatter=float((id*2654435761u)>>24u)*(1.f/255.f);
                const float dist=r*(reflected?2.41f:shadow?1.63f:1.f)*(.94f+.12f*scatter);
                if(!tree&&!rock&&dist>(p.kind==Growth::Brush?52.f:p.kind==Growth::Fern?43.f:27.f))continue;
                if(rock && dist>163.f&&!overview)continue;
                const vec3 extent=tree?vec3(6.76f,14.45f,6.76f)*s:vec3(2.2f*s);
                if(!fr.sees(at+vec3(0,tree?12.63f*s:.36f*s,0),extent))continue;
                Planted instance{{at,s},{std::cos(p.yaw),std::sin(p.yaw),.815f+.372f*scatter,0}};
                if(tree) {
                    const unsigned level=dist<(shadow?16.f:reflected?16.f:23.f)?0:dist<76.f?1:2;
                    if(!level)instance.grade=grades(at,1.27f*s);
                    // Change the crown without shrinking the collision trunk.
                    instance.turn.w=(.731f+.579f*float(((id*308782289u)>>16u)&255u)/255.f)*(level==2?1.156f:level==1?1.07f:1.f);
                    if(p.kind==Growth::Snag)add(Asset(Snag0B+level),instance);
                    else {
                        const unsigned slot=Fir0B+int(p.kind)*6+level*2;
                        add(Asset(slot),instance);
                        add(Asset(slot+1),instance);
                    }
                } else if(rock) {
                    // Sink the loose footing into the bank and vary its
                    // profile independently of the canopy transform.
                    instance.root.y-=s*.089f;
                    instance.turn.w=-.79f-.262f*scatter;
                    add(dist<36.f?Crag:CragFar,instance);
                }
                else if(p.kind==Growth::Fern)add(id&1?BrackenA:BrackenB,instance);
                else if(p.kind==Growth::Brush)add(id&1?BrushA:BrushB,instance);
                else {
                    instance.grade=grades(at,.63f*s);
                    add(Tuft,instance);
                }
                if(!shadow&&!reflected&&dist<17.f&&!tree) {
                    instance.root.y=at.y;
                    instance.turn.w=0;
                    instance.grade=grades(at,.82f*s);
                    add(Scree,instance);
                }
                // The survey plants above drive concealment. Small clumps
                // below the ankle follow them without adding collision.
                if(!shadow&&!reflected&&dist<29 && p.base.y>.43f) {
                    const unsigned count=tree?5:rock?4:p.kind==Growth::Fern?5:3;
                    for(unsigned j=0;j<count;++j) {
                        const auto code=(id*1846927u+j*39916801u+13931u)*2654435769u;
                        const float rnd=float(code&255u)/255.f;
                        const float a=p.yaw+float(j)*2.39996f+float((code>>8)&255u)*.0031f;
                        const float r=tree?(.82f+rnd*1.74f):rock?(.41f+rnd)*s:.22f+rnd*1.16f;
                        const float ca=std::cos(a),sa=std::sin(a);
                        const vec3 root(at.x+sa*r,0,at.z+ca*r);
                        const float y=island.elevation(root.x,root.z);
                        if(y<.39f||std::abs(y-at.y)>1.56f)continue;
                        const float h=(code>>16)/65535.f;
                        const float fade=std::clamp((29.f-dist)*.275f,0.f,1.f);
                        const bool fern=(j==1&&(tree||rock||p.kind==Growth::Fern)&&h>.21f)
                            ||(j==3&&tree&&h>.68f);
                        const float size=(.42f+.74f*h)*fade;
                        if(size<.11f)continue;
                        Planted small{{root.x,y-.008f,root.z,size},{ca,sa,.79f+.48f*rnd,0}};
                        if(!fern)small.grade=grades({root.x,y,root.z},.63f*size);
                        add(fern?(code&256u?BrackenA:BrackenB):Tuft,small);
                    }
                }
            }
        }
    }
};
} // namespace undertow::woodland
