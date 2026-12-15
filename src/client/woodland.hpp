#pragma once
#include "visibility.hpp"
#include "runoff.hpp"
#include "undertow/island.hpp"
#include "undertow/foliage.hpp"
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
        scene.vertices.push_back(bedrock({x,h,z},n,(light<<24)|0x5b5841u));
    }
    std::vector<std::uint32_t> next;
    next.reserve(scene.stationCore+(I::nx-1)*(I::nz-1)*6+scene.indices.size()-site.count);
    next.insert(next.end(),scene.indices.begin(),scene.indices.begin()+scene.stationCore);
    for(int j=0;j<I::nz-1;++j)for(int i=0;i<I::nx-1;++i) {
        if(Gorge::replaces(I::minX+i*gap,I::minZ+j*gap))continue;
        auto a=old+std::uint32_t(j*I::nx+i);
        next.insert(next.end(),{a,a+I::nx,a+1,a+1,a+I::nx,a+I::nx+1});
    }
    Gorge::build(scene,l,next);
    shingle(scene,l,next);
    const auto count=std::uint32_t(next.size());
    next.insert(next.end(),scene.indices.begin()+site.count,scene.indices.end());
    for(std::size_t i=1;i<AssetCount;++i)scene.draws[i].first=scene.draws[i].first-site.count+count;
    site.count=count;
    // Append after the packed assets, outside the opaque and shadow batches.
    scene.tributary.first=std::uint32_t(next.size());
    streams(scene,l,next);
    scene.tributary.count=std::uint32_t(next.size())-scene.tributary.first;
    scene.indices.swap(next);
}
struct AnimalPose {
    struct Part { Asset mesh; glm::mat4 transform; float bend,toe; vec4 limb; };
    std::array<Part,8> parts;
    unsigned count{};
    std::array<vec4,4> paws{};
    void add(Asset mesh,const glm::mat4& model,float bend=0.f,float toe=0.f,vec4 limb={}) {
        parts[count++]={mesh,model,bend,toe,limb};
    }
    template<class Draw> void submit(Draw&& draw) const {
        for(unsigned i=0;i<count;++i) {
            const auto& p=parts[i];
            draw(p.mesh,p.transform,p.bend,p.toe,p.limb);
        }
    }
};
// Solve in the limb's sagittal plane. The toes have an independent roll,
// so the wrist target is one rotated pad length behind the contact point.
// The sign of the rest bend chooses opposite knee solutions fore and aft.
struct LimbAngles {float shoulder,knee,toe;};
inline LimbAngles reachPad(vec3 hip,vec3 elbow,vec3 wrist,vec3 pad,vec3 target,float roll) {
    using glm::vec2;
    auto yz=[](vec3 v) {return vec2(v.y,v.z);};
    auto angle=[](vec2 a,vec2 b) {return std::atan2(a.x*b.y-a.y*b.x,glm::dot(a,b));};
    auto turn=[](vec2 v,float a) {
        const float c=std::cos(a),s=std::sin(a);
        return vec2(c*v.x-s*v.y,s*v.x+c*v.y);
    };
    const vec2 u=yz(elbow-hip),v=yz(wrist-elbow);
    const vec2 aim=yz(target-hip)-turn(yz(pad-wrist),roll);
    const float cosBend=(glm::dot(aim,aim)-glm::dot(u,u)-glm::dot(v,v))/(2.f*glm::length(u)*glm::length(v));
    const float bind=angle(u,v);
    const float knee=std::copysign(std::acos(std::clamp(cosBend,-.963f,.972f)),bind)-bind;
    const float shoulder=angle(u+turn(v,knee),aim);
    return {shoulder,knee,roll-shoulder-knee};
}
enum class AnimalModel { Shorebear, Gloam, Ratchet };
// Calculate each pose once, including the actual pad centres after terrain
// correction. Reflection, contact, sun and camera passes consume the same pose.
inline void animal(const Island& island,const Shorebear& bear,AnimalModel model,float clock,AnimalPose& pose) {
    const bool cat=model==AnimalModel::Gloam;
    const bool ratchet=model==AnimalModel::Ratchet;
    pose.count=0;
    pose.paws.fill(vec4(0));
    const vec3 root(bear.feet.x,bear.feet.y,bear.feet.z);
    const auto yaw=-bear.yaw;
    const vec3 axis(std::sin(bear.yaw),0,-std::cos(bear.yaw));
    const vec3 side(std::cos(bear.yaw),0,std::sin(bear.yaw));
    const bool up=bear.health>0;
    auto slope=[&](vec3 dir,float reach){
        const vec3 back=root-dir*reach,front=root+dir*reach;
        return std::atan2(island.elevation(front.x,front.z)-island.elevation(back.x,back.z),2*reach);
    };
    // The long rear stride spans steeper banks than the outer patrols.
    // Express the cross slope in the already pitched longitudinal plane.
    const float limit=cat||ratchet?.737f:.618f;
    const float along=std::clamp(slope(axis,ratchet?.877f:cat?.783f:.629f),-limit,limit);
    const float lateral=slope(side,.38f);
    const float across=cat||ratchet?std::clamp(std::atan(std::tan(lateral)*std::cos(along)),-.528f,.528f):
                            std::clamp(lateral,-.45f,.45f);
    const float wave=up?bear.stride:0.f;
    const float warning=std::sin(3.141593f*bear.warn/(cat?33.f:41.f));
    const float lurch=bear.warn?warning:
                      bear.rest>61?-.67f*std::sin((bear.rest-61)*.15708f):0;
    const float hurt=std::sin(bear.recoil*.2244f);
    const float breath=up?.0072f*std::sin(clock*2.64f+root.z):0;
    const float tether=glm::smoothstep(0.f,8.f,float(bear.bound))-
                       glm::smoothstep(211.f,219.f,float(bear.bound));
    const float stoop=up?.177f*tether:0.f;
    const float fall=up?0.f:1.f-glm::smoothstep(.0f,14.f,float(bear.recoil));
    auto base=glm::rotate(glm::translate(glm::mat4(1.f),root),yaw,vec3(0,1,0));
    base=glm::rotate(base,along,vec3(1,0,0));
    base=glm::rotate(base,across,vec3(0,0,1));
    const float rise=up?(cat?.015f:.025f)*std::cos(wave*2):0.f;
    base=glm::translate(base,vec3(0,breath+rise-stoop-(cat?.444f:.452f)*fall,0));
    auto pivot=[](glm::mat4 m,vec3 at,float a,vec3 axis){
        return glm::translate(glm::rotate(glm::translate(m,at),a,axis),-at);
    };
    base=pivot(base,{0,cat?.735f:.815f,0},fall*1.391f+.053f*hurt+.017f*std::sin(wave),{0,0,1});
    auto torso=pivot(base,{0,cat?.754f:.84f,0},.066f*lurch-.048f*hurt,{1,0,0});
    const float pant=up?.021f+.015f*std::sin(clock*4.78f+root.z*.64f):.083f;
    const float gape=pant+.622f*glm::smoothstep(.026f,.98f,lurch)+.11f*hurt;
    if(cat) {
        // The shoulder girdle rises on the supporting side. Keep the gaze
        // steadier than the shoulders when the cat lowers into its stride.
        torso=pivot(torso,{0,.736f,0},.034f*std::sin(wave),{0,1,0});
        pose.add(GloamBody,torso);
        auto head=pivot(torso,{0,.755f,-.849f},-.129f+.176f*lurch+.127f*hurt+.017f*std::sin(wave*2),{1,0,0});
        const float glance=up?.042f*std::sin(clock*1.49f+root.x)-.027f*std::sin(wave):0;
        head=pivot(head,{0,.755f,-.849f},glance,{0,1,0});
        pose.add(GloamHead,head,2.f,up?.19f+.81f*warning:0.f);
        pose.add(GloamJaw,pivot(head,{0,.564f,-1.064f},-.81f*gape,{1,0,0}));
        const float swish=up?clock*1.68f+.23f*std::sin(wave)+root.z:0.f;
        pose.add(GloamTail,torso,up?4.f:0.f,swish);
    } else if(ratchet) {
        // The collar carries the shoulder housings. The jaw opens about
        // the hinge behind the last tooth, independent of the low head roll.
        torso=pivot(torso,{0,.753f,-.214f},.028f*std::sin(wave),{0,1,0});
        pose.add(RatchetBody,torso);
        auto head=pivot(torso,{0,.753f,-.825f},.066f+.084f*lurch+.13f*hurt+.026f*std::cos(wave*2),{1,0,0});
        head=pivot(head,{0,.753f,-.825f},up?.052f*std::sin(1.43f*clock+root.x):0.f,{0,1,0});
        pose.add(RatchetHead,head);
        pose.add(RatchetJaw,pivot(head,{0,.631f,-1.063f},-.77f*gape,{1,0,0}));
    } else {
        pose.add(BearBody,torso);
        auto head=pivot(torso,{0,.883f,-.683f},.196f*lurch+.16f*hurt+.041f*std::sin(wave*2)-.07f,{1,0,0});
        head=pivot(head,{0,.883f,-.683f},.07f*std::cos(wave)+.044f*std::sin(clock*1.28f),{0,1,0});
        pose.add(BearHead,head);
        pose.add(BearJaw,pivot(head,{0,.777f,-1.072f},-gape,{1,0,0}));
    }
    // Follow the ground at each paw, not just the centre of the animal.
    // Opposite knee and wrist rotations keep the pads flat in stance.
    // The rigid upper joint advances by the amount lost to lower flexion.
    // A warning or a snare can interrupt a chase at any point in its
    // stride. Settle the legs over several ticks instead of cutting directly
    // to a four-paw stance, then ease into the first step after recovery.
    float walk=up?1.f:0.f;
    if(bear.warn)walk*=glm::smoothstep(cat?24.f:32.f,cat?32.f:40.f,float(bear.warn));
    walk*=1.f-tether;
    if(bear.rest>55)walk*=1.f-glm::smoothstep(55.f,63.f,float(bear.rest));
    for(unsigned j=0;j<4;++j) {
        const bool fore=j<2;
        const float sign=(j%2)?1.f:-1.f;
        const auto hinge=ratchet?(fore?vec3(.267f*sign,.758f,-.339f):vec3(.168f*sign,.781f,.829f)):
                         cat?(fore?vec3(.198f*sign,.824f,-.53f):vec3(.174f*sign,.753f,.614f)):
                             (fore?vec3(.205f*sign,.865f,-.464f):vec3(.194f*sign,.863f,.602f));
        const auto elbow=ratchet?(fore?vec3(.396f*sign,.467f,-.177f):vec3(.194f*sign,.513f,.731f)):
                         cat?(fore?vec3(hinge.x,.510f,-.369f):vec3(hinge.x,.503f,.496f)):
                             (fore?vec3(hinge.x,.531f,-.380f):vec3(hinge.x,.55f,.528f));
        const auto wrist=ratchet?(fore?vec3(.46f*sign,.219f,-.594f):vec3(.209f*sign,.337f,1.153f)):
                         cat?(fore?vec3(hinge.x,.162f,-.649f):vec3(hinge.x,.164f,.847f)):
                             (fore?vec3(hinge.x,.16f,-.514f):vec3(hinge.x,.186f,.687f));
        const auto pad=ratchet?(fore?vec3(.463f*sign,0,-.849f):vec3(.211f*sign,0,.915f)):
                       cat?(fore?vec3(.232f*sign,0,-.791f):vec3(.191f*sign,0,.703f)):
                           (fore?vec3(hinge.x,0,-.573f):vec3(hinge.x,0,.618f));
        const float a=wave+(fore?0.f:(ratchet?2.87f:cat?2.96f:2.57f))+(j%2?3.141593f:0.f);
        // Advance a stance paw backward at exactly the travelled distance.
        // During swing it returns to the next print with continuous speed.
        const bool chase=bear.target!=-1;
        const float step=chase?1.067f:1.42f;
        const float radians=predatorStride(bear.target);
        const float cycle=glm::fract((a-3.141593f+step)/6.2831853f)*6.2831853f;
        const float t=glm::clamp((cycle-2.f*step)/(6.2831853f-2.f*step),0.f,1.f);
        const float swing=std::sin(t*3.141593f);
        const float flight=walk*swing*swing;
        const float travel=walk*(cycle-step-6.2831853f*t*t*(3.f-2.f*t))/radians;
        const auto mesh=Asset((ratchet?RatchetFL:cat?GloamFL:BearFL)+j);
        if(!up) {
            pose.add(mesh,torso);
            continue;
        }
        const float offsetX=pad.x*std::cos(across);
        const float depth=(pad.z+travel)*std::cos(along)+pad.x*std::sin(across)*std::sin(along);
        auto pin=root+side*offsetX-axis*depth;
        const auto ground=[&](vec3 p) {return island.elevation(p.x,p.z);};
        const float floor=ground(pin);
        const float ahead=ground(pin+axis*.101f),behind=ground(pin-axis*.101f);
        const float grade=std::atan2(ahead-behind,.202f);
        const float roll=std::clamp(grade-along,-.293f,.293f)-flight*(.55f-.49f*t);
        pin.y=floor+(fore?.147f:.129f)*flight-.0054f;
        // Let the shoulder blade glide over the ribs. Keep the solved paw
        // on the ground even while the spine turns and breathes above it.
        vec3 aim=glm::transpose(glm::mat3(torso))*(pin-vec3(torso[3]));
        aim.z-=travel*(fore?.155f:.192f);
        const auto bend=reachPad(hinge,elbow,wrist,pad,aim,roll);
        auto leg=pivot(torso,hinge,bend.shoulder,{1,0,0});
        const auto ankle=pivot(pivot(leg,elbow,bend.knee,{1,0,0}),wrist,bend.toe,{1,0,0});
        const vec3 foot=vec3(ankle*vec4(pad,1));
        const vec3 shift=pin-foot;
        // A paw reaching over a ledge cannot pull the limb out of its socket.
        vec3 correction=shift*std::min(1.f,.144f/std::max(.001f,glm::length(shift)));
        // Probe the ends of the actual tilted pads. A seam in the ground
        // can touch one toe before the middle, especially on a cross slope.
        const vec3 at=foot+correction;
        auto contact=[&](float x,float z) {
            const auto d=glm::mat3(ankle)*vec3(x,0,z);
            return ground(at+d)-d.y;
        };
        const float half=cat?.091f:fore?.131f:.098f;
        const float tips=cat?-.077f:fore?-.126f:-.099f;
        const float toe=std::max(contact(half,tips),contact(-half,tips));
        const float rear=std::max(contact(half,.006f),contact(-half,.006f));
        const float support=std::max({ground(at),toe,rear,contact(0,.072f)});
        correction.y+=std::clamp(support+pin.y-floor-at.y,-.063f,.063f);
        leg[3]+=vec4(correction,0);
        pose.paws[j]=vec4(foot+correction,cat?.112f:.151f);
        const vec3 slide=glm::transpose(glm::mat3(torso))*correction;
        pose.add(mesh,leg,bend.knee,bend.toe,{bend.shoulder,slide.y,slide.z,flight});
    }
}
struct Planted {vec4 root,turn,grade{};};
static_assert(sizeof(Planted)==48);
inline constexpr std::size_t capacity=65536;
// One compact transform per visible instance, gathered into a few draws.
// Nothing is duplicated in the landscape file or rebuilt as a tree moves
// across the near, middle and distant detail ranges.
struct Stands {
    std::vector<Gorge::Fragment> outcrops;
    std::array<std::vector<Planted>,Tuft-Fir0B+2> lists;
    static bool foliage(Asset a) {
        return (a<=Pine2N && (int(a)-int(Fir0B))%2!=0) || (a>=BrackenA&&a<=BrushB);
    }
    // A plant can overhang its 10 m cell by the crown radius of a
    // full-sized, rotated cedar. Use this box in both visibility tests.
    static constexpr float cellReach=16.5f;
    // At fraction t along the view rays, every ray into the cell passes
    // through a square of half-width cellReach*t. If every vertex under
    // that square is above the highest ray, the triangular ground hides
    // the entire stand. The separately modelled gorge is never a witness.
    static bool behindRidge(const Island& land,vec3 eye,vec3 delta,float high) {
        using I=Island;
        for(float t:{.10f,.18f,.27f,.38f,.50f,.64f,.79f,.90f}) {
            const float span=cellReach*t;
            const vec3 at=eye+delta*t;
            const float top=eye.y+t*(high-eye.y)+.31f;
            if(at.x-span<I::minX || at.x+span>=-I::minX ||
               at.z-span<I::minZ || at.z+span>=-I::minZ)continue;
            const int x=int((at.x-I::minX-span)/I::spacing),z=int((at.z-I::minZ-span)/I::spacing);
            const int endX=int((at.x-I::minX+span)/I::spacing)+1;
            const int endZ=int((at.z-I::minZ+span)/I::spacing)+1;
            if(endX>=I::nx||endZ>=I::nz)continue;
            if(land.ground[((z+endZ)/2)*I::nx+(x+endX)/2]<=top)continue;
            if(x*I::spacing+I::minX<Gorge::east && endX*I::spacing+I::minX>Gorge::west &&
               z*I::spacing+I::minZ<Gorge::north && endZ*I::spacing+I::minZ>Gorge::south)continue;
            bool hidden=true;
            for(int j=z;j<=endZ&&hidden;++j)for(int i=x;i<=endX;++i)
                if(land.ground[j*I::nx+i]<=top){hidden=false;break;}
            if(hidden)return true;
        }
        return false;
    }
    void collect(const Island& island,const Frustum& fr,vec3 eye,bool reflected,bool shadow,bool overview) {
        for(auto& l:lists)l.clear();
        auto add=[&](Asset id,Planted p){lists[id-Fir0B].push_back(p);};
        // Each N section contributes different branches. Keep 2N in every
        // pass and add finer sprays without rescaling the original boughs.
        // Bark uses grade for the roots. Needle cards use it for width.
        auto evergreen=[&](unsigned trunk,unsigned level,Planted plant,float range) {
            add(Asset(trunk+level*2),plant);
            const auto width=foliage::sprays(range);
            plant.grade={1,0,0,0};
            add(Asset(trunk+5),plant);
            if(width.side>0) {
                plant.grade.x=width.side;
                add(Asset(trunk+3),plant);
            }
            if(width.fine>0) {
                plant.grade.x=width.fine;
                add(Asset(trunk+1),plant);
            }
        };
        // Inaccessible shelves collect soil on the exposed shoulders.
        // The crown starts inside the same stone used to build the wall.
        if(!reflected&&fr.sees({-139.f,67.f,72.f},{25.f,45.f,38.f})&&
           glm::length(eye-vec3(-139,67,72))<156.f) {
            if(outcrops.empty())outcrops=Gorge::fragments(island);
            for(const auto& stone:outcrops) {
                const auto id=stone.seed;
                const auto& p=stone.root;
                if(std::abs(p.z-72.f)<5.63f||p.y>92.f)continue;
                const bool lower=p.x> -126.f;
                if(lower&&(id%3==0||stone.span.x<.43f))continue;
                const float scatter=foliage::variation(id);
                const bool tree=!lower&&id%6==0&&std::abs(p.z-72.f)>7.54f&&stone.span.x>.91f;
                if(!tree&&(id%4==1||shadow))continue;
                const auto root=p+vec3(0,stone.span.y*(tree?.682f:.82f),0);
                if(!fr.sees(root+vec3(0,tree?6.5f:1.f,0),tree?vec3(4,7.75f,4):vec3(2)))continue;
                const float size=tree?.201f+.325f*scatter:lower?.351f+.673f*scatter:.546f+1.017f*scatter;
                const float yaw=stone.yaw+id%17;
                Planted plant{{root,size},{std::cos(yaw),std::sin(yaw),.748f+.395f*scatter,0}};
                if(tree) {
                    const float range=glm::length(root-eye);
                    const unsigned trunk=std::array{Fir0B,Cedar0B,Pine0B}[id/41%3];
                    plant.turn.w=foliage::spread(id);
                    evergreen(trunk,range>62.f||shadow?2:1,plant,range/std::max(.28f,size));
                } else if(glm::length(root-eye)<85.f) {
                    add(id%9==0?(id&128?BrushA:BrushB):(id&32?BrackenA:BrackenB),plant);
                }
            }
        }
        // Four signed local slopes keep opposite sides of a root ball or a
        // grass clump on the ground even at the crown of a narrow ridge.
        auto grades=[&](vec3 point,float span) {
            auto rise=[&](float x,float z) {
                return (island.elevation(point.x+x*span,point.z+z*span)-point.y)/span;
            };
            return vec4(rise(1,0),rise(0,1),rise(-1,0),rise(0,-1));
        };
        const bool ridges=!shadow&&!reflected&&!overview&&
            std::abs(eye.x)<-Island::minX&&std::abs(eye.z)<-Island::minZ&&
            eye.y>island.soil(eye.x,eye.z);
        for(int j=0;j<Island::cz;++j)for(int i=0;i<Island::cx;++i) {
            const auto& cell=island.grid[j*Island::cx+i];
            if(cell.plants.empty())continue;
            const vec3 center((i+.5f)*Island::chunk+Island::minX,(cell.high+cell.low)*.5f,
                              (j+.5f)*Island::chunk+Island::minZ);
            const vec3 delta=center-eye;
            const float flat=delta.x*delta.x+delta.z*delta.z;
            const float radius=overview?990.f:reflected?130.f:shadow?135.f:337.f;
            if(flat>radius*radius || !fr.sees(center,{cellReach,(cell.high-cell.low)*.5f,cellReach}))continue;
            if(ridges && flat>66.f*66.f && behindRidge(island,eye,delta,cell.high))continue;
            for(auto id:cell.plants) {
                const auto& p=island.plants[id];
                const vec3 at(p.base.x,p.base.y,p.base.z);
                const float r=glm::length(at-eye),s=p.scale;
                const bool tree=p.kind<=Growth::Snag;
                const bool rock=p.kind==Growth::Boulder;
                const float scatter=foliage::variation(id);
                const float dist=foliage::band(r*(reflected?2.41f:shadow?1.63f:1.f),scatter);
                if(!tree&&!rock&&dist>(p.kind==Growth::Brush?foliage::brushEnd:p.kind==Growth::Fern?foliage::fernEnd:27.f))continue;
                if(rock && dist>163.f&&!overview)continue;
                // Include the widest rotated cedar and its wind travel.
                const float radiusXZ=tree?5.61f*std::max(1.f,foliage::spread(id)):2.2f;
                const vec3 extent=vec3(radiusXZ,tree?14.45f:2.2f,radiusXZ)*s;
                if(!fr.sees(at+vec3(0,tree?12.63f*s:.36f*s,0),extent))continue;
                Planted instance{{at,s},{std::cos(p.yaw),std::sin(p.yaw),.815f+.372f*scatter,0}};
                if(tree) {
                    const unsigned level=foliage::trunk(dist,shadow||reflected?16.f:23.f);
                    if(level<2)instance.grade=grades(at,1.27f*s);
                    instance.turn.w=foliage::spread(id);
                    if(p.kind==Growth::Snag)add(Asset(Snag0B+level),instance);
                    else evergreen(Fir0B+int(p.kind)*6,level,instance,dist);
                } else if(rock) {
                    // Sink the loose footing into the bank and vary its
                    // profile independently of the canopy transform.
                    instance.root.y-=s*.089f;
                    instance.turn.w=-.79f-.262f*scatter;
                    Island::Creek bed;
                    if(streamStone(p,bed)) {
                        // The creek descends by several metres through a
                        // reach. Tilt the wet edge with the current.
                        const float rise=Island::runoff(at.x+.5f).level-Island::runoff(at.x-.5f).level;
                        const float ledge=1.f-glm::smoothstep(-111.f,-54.f,at.x);
                        const float split=foliage::variation(id*397u+83u);
                        instance.root.y=at.y-.135f*s;
                        instance.turn.w=-.951f-.083f*scatter;
                        instance.grade={.798f+.331f*split,.47f*ledge+.53f*scatter,bed.level,rise};
                    }
                    add(dist<(instance.grade.x>0?62.f:36.f)?Crag:CragFar,instance);
                }
                else if(p.kind==Growth::Fern)add(id&1?BrackenA:BrackenB,instance);
                else if(p.kind==Growth::Brush)add(id&1?BrushA:BrushB,instance);
                else {
                    instance.grade=grades(at,.63f*s);
                    add(Tuft,instance);
                }
                if(!shadow&&!reflected&&dist<17.f&&!tree&&at.y>.074f) {
                    instance.root.y=at.y;
                    instance.turn.w=0;
                    instance.grade=grades(at,.82f*s);
                    add(Scree,instance);
                }
                // The survey plants above drive concealment. Small clumps
                // below the ankle follow them without adding collision.
                const bool bank=at.x> -128.f&&at.x<39.f&&std::abs(at.z-72.f)<24.f;
                const float verge=bank?43.f:29.f;
                if(!shadow&&!reflected&&dist<verge && p.base.y>.43f) {
                    // Low grass takes root in pockets of silt on the
                    // creek banks. Leave the rocky races and scree bare.
                    const unsigned clump=tree?5:rock?4:p.kind==Growth::Fern?5:3;
                    const unsigned count=bank?clump+5+id%5:clump;
                    for(unsigned j=0;j<count;++j) {
                        const auto code=(id*1846927u+j*39916801u+13931u)*2654435769u;
                        const float rnd=float(code&255u)/255.f;
                        const float a=p.yaw+float(j)*2.39996f+float((code>>8)&255u)*.0031f;
                        const float r=j>=clump?.63f+rnd*2.43f:
                                      tree?(.82f+rnd*1.74f):rock?(.41f+rnd)*s:.22f+rnd*1.16f;
                        const float ca=std::cos(a),sa=std::sin(a);
                        const vec3 root(at.x+sa*r,0,at.z+ca*r);
                        const float y=island.elevation(root.x,root.z);
                        if(y<.39f||std::abs(y-at.y)>1.56f)continue;
                        if(y<Island::waterAt({root.x,y,root.z},.31f)+.145f)continue;
                        const float h=(code>>16)/65535.f;
                        const float fade=std::clamp((verge-dist)*(bank?.164f:.275f),0.f,1.f);
                        const bool fern=(j==1&&(tree||rock||p.kind==Growth::Fern)&&h>.21f)
                            ||(j==3&&tree&&h>.68f);
                        const float size=(j>=clump?.37f+.546f*h:.42f+.74f*h)*fade;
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
