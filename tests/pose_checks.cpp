#include "motion.hpp"
#include "undertow/island.hpp"
#include "gear.hpp"
#include "woodland.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace undertow;
namespace {
using glm::vec3;
using Matrices=std::array<glm::mat4,jointCount*3>;

vec3 skin(const Matrices& pose,const Vertex& v) {
    vec3 q{};
    for(int n=0;n<32;n+=8) {
        const unsigned weight=(v.weights>>n)&255;
        if(weight) q+=vec3(pose[(v.joints>>n)&255]*glm::vec4(xyz(v.position),1))*(weight/255.f);
    }
    return q;
}
struct Stats {
    int samples{};
    float drift{},below{},gap{},knee{};
};
void checkGait(const World& world,const Scene& scene,Role role,int leg,Stats& stats) {
    const auto& bind=scene.bind[int(role)];
    const auto draw=scene.draws[role==Role::Cyborg?CyborgBody:AlienBody];
    std::vector<Vertex> sole;
    // Use actual skinned vertices, including the back of the heel.
    for(auto i=draw.first;i<draw.first+draw.count;i+=31) {
        const auto& v=scene.vertices[scene.indices[i]];
        if((v.position.x>0)==bool(leg) && v.position.y<.16f)sole.push_back(v);
    }
    if(sole.empty())throw std::runtime_error("Missing foot geometry");
    const int knee=14+4*leg, toe=knee+2;
    for(int ramp:{0,1,-1})for(int direction:{1,-1})for(int start:{0,5,11}) {
        if(!ramp && (direction<0||start))continue;
        const float high=ramp>0?2.f:-6.f;
        for(float speed:{2.25f,4.25f,6.6f,8.15f}) {
            View v{};
            v.observer=true;
            v.match.phase=Phase::Hunt;
            auto& p=v.match.players[1];
            v.match.players[0].role=role==Role::Alien?Role::Cyborg:Role::Alien;
            p.active=p.grounded=true;
            p.role=role;
            p.crouched=speed<3;
            v.remoteLow=float(p.crouched);
            const float length=strideMetres(speed);
            const float heading=(ramp?ramp:1)*direction;
            p.yaw=heading<0?3.14159265f:0;
            p.velocity.z=-heading*speed;
            vec3 planted{},prior{};
            constexpr int count=128;
            // Include the preceding swing so landing errors cannot be
            // hidden by initializing the first sample in a planted pose.
            for(int i=-count/2;i<count;++i) {
                const float phase=float(i)/count;
                const float distance=length*phase;
                v.stride=(phase-.19f-.5f*leg)*6.2831853f;
                v.seconds=(phase+.5f)*length/speed;
                p.feet={1.8f,0,17-distance};
                if(ramp) {
                    const float run=4.f-direction*(distance-1.45f+start*8.f/(21*12));
                    p.feet={1.8f,3.6f-.45f*run,high+ramp*run};
                }
                advanceStride(v,scene.bind,world,length/(count*speed));
                if(i<0)continue;
                Matrices a{};
                animate(a,scene.bind,v,world);
                ++stats.samples;
                auto point=[&](int j){return vec3(a[j]*glm::vec4(xyz(bind[j]),1));};
                const auto k=point(knee),t=point(toe);
                if(!std::isfinite(k.x+k.y+k.z+t.x+t.y+t.z))
                    throw std::runtime_error("Non-finite leg pose");
                if(i)stats.knee=std::max(stats.knee,glm::distance(k,prior));
                prior=k;
                float clearance=100;
                for(const auto& vert:sole) {
                    const auto q=skin(a,vert);
                    const float z=p.feet.z+heading*q.z;
                    const float tread=std::floor(ramp*(z-high)*21/8);
                    const float height=ramp?3.6f-(tread+.45f)*3.6f/21+.009f:0.f;
                    clearance=std::min(clearance,p.feet.y+q.y-height);
                }
                stats.below=std::max(stats.below,-clearance);
                // Check the first 35 cm of travel on steps and 67 cm on flat ground.
                if(distance<(ramp?.35f:.67f)) {
                    vec3 here=xyz(p.feet)+vec3(t.x*heading,t.y,t.z*heading);
                    if(!i)planted=here;
                    stats.drift=std::max(stats.drift,glm::distance(planted,here));
                    stats.gap=std::max(stats.gap,clearance);
                }
            }
        }
    }
}

// On level stretches the paw should remain in one place while the animal
// travels over it. Exercise both cadences using the patrol's distance clock.
void checkPaws(const Island& ground) {
    using woodland::AnimalModel;
    for(auto model:{AnimalModel::Gloam,AnimalModel::Ratchet})for(bool chase:{false,true}) {
        const bool cat=model==AnimalModel::Gloam;
        const float speed=chase?(cat?4.93f:4.37f):1.32f;
        Shorebear b{};
        b.target=chase?0:-1;
        vec3 start[4]{};
        int count[4]{},planted[4]{};
        float slide=0;
        for(int i=0;i<161;++i) {
            const float travel=(i-80)*speed/60.f;
            b.feet={-26.196f,0,-61.7441f-travel};
            b.feet.y=ground.elevation(b.feet.x,b.feet.z);
            b.stride=.734f+travel*predatorStride(b.target);
            woodland::AnimalPose pose;
            woodland::animal(ground,b,model,7.125f+i/60.f,pose);
            for(int j=0;j<4;++j) {
                const vec3 pad(pose.paws[j]);
                const float gap=pad.y-ground.elevation(pad.x,pad.z);
                if(!std::isfinite(gap)||gap<-.015f)throw std::runtime_error("Invalid paw height");
                if(gap>-.002f){count[j]=0;continue;}
                if(!count[j]++)start[j]=pad;
                if(count[j]>=3) {
                    ++planted[j];
                    slide=std::max(slide,glm::distance(start[j],pad));
                }
            }
        }
        std::cout<<(cat?"Gloam":"Ratchet")<<(chase?" pursuit":" patrol")<<", stance drift "<<slide<<'\n';
        for(int samples:planted)if(samples<18||slide>.012f)
            throw std::runtime_error("Predator stance or stride regressed");
    }
}

void checkGloamCover(const Island& ground) {
    Shorebear b;
    b.feet=ground.dens[7];
    const auto covered=gloamCoat(ground,b,{},-1.f);
    b.warn=1;
    const auto revealed=gloamCoat(ground,b,covered,.2f);
    auto stepped=covered;
    for(int i=0;i<24;++i)stepped=gloamCoat(ground,b,stepped,1.f/120);
    if(!(covered.w>.92f && revealed.w>.07f && revealed.w<.102f
         && glm::length(stepped-revealed)<.00001f && glm::vec3(revealed)==glm::vec3(covered)))
        throw std::runtime_error("Gloam reveal depends on frame rate or lost its cover colour");
    b.warn=0;
    b.target=0;
    if(gloamCoat(ground,b,covered,-1.f).w!=0.f)
        throw std::runtime_error("Gloam kept its disguise in pursuit");
    b.target=-1;
    const auto settled=gloamCoat(ground,b,{},1.3f);
    b.feet=ground.dens[6];
    if(!(settled.w>.89f && settled.w<.94f) || gloamCoat(ground,b,settled,-1.f).w!=0.f)
        throw std::runtime_error("Gloam must settle into cover and shed pigment outside it");
    std::cout<<"Gloam cover "<<covered.w<<", reveal after 200 ms "<<revealed.w
             <<", recovery after 1.3 s "<<settled.w<<'\n';
}

// Plant on both faces of a bank in the western watershed. Use the actual
// skin weights and terrain under the toe, including across triangle seams.
void checkBank(World island,const Scene& scene) {
    expandIsland(island);
    checkPaws(*island.land);
    checkGloamCover(*island.land);
    float miss=0.f,slide=0.f;
    for(int model=0;model<4;++model) {
        const auto role=Role(model%2);
        const auto draw=scene.draws[hunterBodies[model]];
        const auto& bind=scene.bind[int(role)];
        std::array<std::vector<Vertex>,2> feet;
        for(auto i=draw.first;i<draw.first+draw.count;i+=13) {
            const auto& vertex=scene.vertices[scene.indices[i]];
            if(vertex.position.y<.17f)feet[vertex.position.x>0].push_back(vertex);
        }
        for(int leg=0;leg<2;++leg)for(int direction=0;direction<8;++direction)
        for(float speed:{0.f,2.3f,6.2f}) {
            View v{};
            v.match.wild=true;v.match.phase=Phase::Hunt;v.observer=true;
            auto& p=v.match.players[1];p.role=role;
            v.match.players[0].role=Role(1-int(role));
            p.active=p.grounded=true;p.crouched=speed==2.3f;v.remoteLow=float(p.crouched);
            p.yaw=direction*.785398163f;
            const float c=std::cos(p.yaw),s=std::sin(p.yaw);
            p.velocity={s*speed,0,-c*speed};
            vec3 planted{};
            for(int i=0;i<(speed==0?1:24);++i) {
                const float travel=i*dt*speed;
                if(travel>.37f)break;
                p.feet={-26.23f+s*travel,0,54.92f-c*travel};
                p.feet.y=island.land->elevation(p.feet.x,p.feet.z);
                v.stride=(travel/strideMetres(speed)-.19f-.5f*leg)*6.2831853f;
                v.seconds=i*dt;
                advanceStride(v,scene.bind,island,dt);
                Matrices pose{};
                animate(pose,scene.bind,v,island);
                auto place=[&](vec3 q){return xyz(p.feet)+vec3(c*q.x-s*q.z,q.y,s*q.x+c*q.z);};
                const int toe=16+4*leg;
                const auto point=place(vec3(pose[toe]*glm::vec4(xyz(bind[toe]),1)));
                if(!i)planted=point;
                slide=std::max(slide,distance(point,planted));
                float clearance=10.f;
                for(const auto& vertex:feet[leg]) {
                    const auto pos=place(skin(pose,vertex));
                    clearance=std::min(clearance,pos.y-island.land->elevation(pos.x,pos.z));
                }
                miss=std::max(miss,std::abs(clearance));
            }
        }
    }
    std::cout<<"Forest bank, maximum ground error "<<miss<<", loaded toe drift "<<slide<<'\n';
    if(miss>.015f||slide>.004f)throw std::runtime_error("Lost footing on an island slope");
}

void checkFace(const Scene& scene) {
    // Double-sided lighting can hide reversed surfaces. Check the actual
    // render data, after conversion from Blender coordinates and binding.
    const auto draw=scene.draws[CyborgBody];
    int brow=0,eyes[2]{};
    for(auto i=draw.first;i<draw.first+draw.count;++i) {
        const auto& v=scene.vertices[scene.indices[i]];
        const auto& p=v.position;
        if(v.material==24 && std::abs(p.x)<.043f && p.y>1.65f && p.y<1.68f && p.z<-.11f) {
            if(!(v.normal.z<0))throw std::runtime_error("Forehead faces inward");
            ++brow;
        }
        if(v.material==26) {
            if(!(v.normal.z<0))throw std::runtime_error("Cornea faces inward");
            ++eyes[p.x>0];
        }
    }
    if(!brow||!eyes[0]||!eyes[1])throw std::runtime_error("Missing facial surfaces");
    // After UNORM conversion, each lock must preserve a nonzero direction.
    const auto woven=[](const Vertex& v) {
        return v.material==25 && v.uv[0]>131 && v.uv[0]<2621;
    };
    bool found=false,lashed[2]{};
    for(auto i=draw.first;i<draw.first+draw.count;i+=3) {
        const auto& a=scene.vertices[scene.indices[i]];
        const auto& b=scene.vertices[scene.indices[i+1]];
        const auto& c=scene.vertices[scene.indices[i+2]];
        // A lash rotates about one attachment, even where the tips
        // extend past the neighbouring lid vertex. Do not interpolate
        // a different joint across the same triangle.
        if(a.material==59) {
            if(a.uv!=b.uv || a.uv!=c.uv || a.uv[0]==0 || a.uv[1]==0)
                throw std::runtime_error("Lost lash attachment");
            lashed[a.position.x>0]=true;
        }
        if(!woven(a)&&!woven(b)&&!woven(c))continue;
        const int du=b.uv[0]-a.uv[0],dv=b.uv[1]-a.uv[1];
        const int eu=c.uv[0]-a.uv[0],ev=c.uv[1]-a.uv[1];
        if(!woven(a)||!woven(b)||!woven(c)||du*ev==dv*eu)
            throw std::runtime_error("Hair tangent lost across a UV seam");
        found=true;
    }
    if(!found)throw std::runtime_error("Missing braid directions");
    if(!lashed[0]||!lashed[1])throw std::runtime_error("Missing upper lashes");

    // Both lenses face outward. The third eyelid relies on an unbroken
    // disc chart, nasal corner first, even on the reflected half.
    const auto alien=scene.draws[AlienBody];
    unsigned chart[2]{};
    for(auto i=alien.first;i<alien.first+alien.count;++i) {
        const auto& v=scene.vertices[scene.indices[i]];
        if(v.material!=27)continue;
        const bool right=v.position.x>0;
        const vec3 outward{right?.609f:-.609f,.04f,-.794f};
        if(glm::dot(outward,xyz(v.normal))<=0.f)throw std::runtime_error("Mantle's cornea faces inward");
        const float x=v.uv[0]/32767.5f-1.f,y=v.uv[1]/32767.5f-1.f;
        if(x*x+y*y>1.0001f)throw std::runtime_error("Cornea outside blink chart");
        if(x<-.98f&&std::abs(v.position.x)<.065f)chart[right]|=1;
        if(x> .98f&&std::abs(v.position.x)>.065f)chart[right]|=2;
        if(y<-.98f&&v.position.y<1.68f)chart[right]|=4;
        if(y> .98f&&v.position.y>1.68f)chart[right]|=8;
        if(x*x+y*y<.00001f)chart[right]|=16;
    }
    if(chart[0]!=31||chart[1]!=31)throw std::runtime_error("Incomplete corneal sweep");
}

void checkSideStep(const World& w,const Scene& scene,Role role) {
    const auto& bind=scene.bind[int(role)];
    float separation=1.f,slide=0;
    for(int leg:{0,1})for(float speed:{2.25f,4.02f,5.45f,8.72f})for(int dir:{-1,1}) {
        View v{};
        v.observer=true;
        v.match.phase=Phase::Hunt;
        v.match.players[0].role=role==Role::Cyborg?Role::Alien:Role::Cyborg;
        auto& p=v.match.players[1];
        p.role=role;
        p.grounded=p.active=true;
        p.crouched=speed==2.25f;
        v.remoteLow=float(p.crouched);
        p.velocity.x=dir*speed;
        const auto length=strideMetres(speed);
        vec3 planted{};
        for(int i=-64;i<128;++i) {
            const float phase=i/128.f;
            v.stride=(phase-.19f-.5f*leg)*6.2831853f;
            p.feet={1.8f+phase*length*dir,0,17};
            advanceStride(v,scene.bind,w,length/(128*speed));
            if(i<0)continue;
            Matrices a{};
            animate(a,scene.bind,v,w);
            auto toe=[&](int j){return vec3(a[j]*glm::vec4(xyz(bind[j]),1));};
            const auto left=toe(16),right=toe(20);
            if(!std::isfinite(left.x+right.x))throw std::runtime_error("Invalid lateral stride");
            separation=std::min(separation,right.x-left.x);
            const vec3 tip=xyz(p.feet)+(leg?right:left);
            if(!i)planted=tip;
            if(phase*length<.21f)slide=std::max(slide,distance(planted,tip));
        }
    }
    std::cout<<"Side step, minimum toe separation "<<separation<<", drift "<<slide<<'\n';
    if(separation<.134f||slide>.01f) throw std::runtime_error("Side step crossed or slid");
}

// Two corner catches in first-hunt, a lower wet-store and both oblique
// approaches to the tallest crate. Check wrist rotation as well as contact.
// Measure actual fingers in both palettes, including their approach and exit.
void checkVault(const Scene& scene,const World& w,Role role) {
    const bool alien=role==Role::Alien;
    const auto draw=scene.draws[alien?AlienBody:CyborgBody];
    std::array<std::vector<vec3>,2> hands;
    std::vector<Vertex> legs;
    for(auto i=draw.first;i<draw.first+draw.count;i+=7) {
        const auto& v=scene.vertices[scene.indices[i]];
        for(int k=0;k<32;k+=8)if(((v.weights>>k)&255)>248) {
            auto joint=(v.joints>>k)&255;
            if(joint==8||joint==12)hands[(joint-8)/4].push_back(xyz(v.position));
            if(joint>=13 && joint<=20 && (i-draw.first)%11==0)legs.push_back(v);
        }
    }
    float penetration=0,gap=0,drift=0,bend=0,plantBend=0;
    if(legs.empty())throw std::runtime_error("Missing leg samples");
    float wristStep=0,elbowStep=0,tipStep=0,legCut=0;
    struct Attempt { Vec3 from;float yaw; };
    const Attempt reel{{11.546512f,0,-16.858658f},4.73672f};
    const Attempt crate{{11.005f,0,9.334954f},1.63529f};
    const Attempt low{{-10.885f,0,5.7f},.990796f};
    const Attempt right{{-7.8f,0,-8.391f},.67f};
    const Attempt left{{-7.8f,0,-8.391f},-.67f};
    // Begin almost flush with these faces. The wrist can pass right
    // beside the shoulder at these angles, especially with long hands.
    const Attempt close{{-7.8f,0,-8.513f},-.67f};
    const Attempt flush{{-7.8f,0,-8.513f},0.f};
    const Attempt shortEdge{{-9.94f,0,-8.943f},.67f};
    const Attempt corner{{11.7f,0,-11.993f},.67f};
    for(auto start:{reel,crate,low,right,left,close,flush,shortEdge,corner})for(bool remote:{false,true}) {
        View v{};
        v.seat=remote?1:0;
        v.observer=remote;
        v.match.phase=Phase::Hunt;
        v.match.players[1].role=alien?Role::Cyborg:Role::Alien;
        auto& p=v.match.players[0];
        p.role=role;p.active=p.grounded=true;
        p.feet=start.from;p.yaw=start.yaw;
        if(!vaultTarget(w,v.match,0,p,p.vaultTo))throw std::runtime_error("Vault route blocked");
        p.vaultFrom=p.feet;p.grounded=false;
        const auto found=std::find_if(w.solids.begin(),w.solids.end(),[&](const auto& box) {
            auto to=p.vaultTo;
            return std::abs(box.hi.y-to.y)<.001f && box.lo.x<to.x && box.hi.x>to.x &&
                   box.lo.z<to.z && box.hi.z>to.z;
        });
        if(found==w.solids.end())throw std::runtime_error("Missing grip surface");
        const auto& box=*found;
        const float c=std::cos(p.yaw),s=std::sin(p.yaw);
        std::array<vec3,2> hold{},lastWrist{},lastElbow{},lastTip{};
        for(int j=1;j<vaultTicks;++j) {
            p.vault=std::uint8_t(vaultTicks-j);
            v.seconds=46.f+j*dt;
            Matrices pose{};
            animate(pose,scene.bind,v,w);
            const auto root=xyz(bodyOrigin(p));
            // In first person the lower body is hidden. Inspect the actual
            // visible thigh, boot and hock from the other player's palette.
            if(remote)for(const auto& sample:legs) {
                const auto q=skin(pose,sample);
                const auto foot=root+vec3(c*q.x-s*q.z,q.y,s*q.x+c*q.z);
                legCut=std::max(legCut,std::min({foot.x-box.lo.x,box.hi.x-foot.x,
                    foot.z-box.lo.z,box.hi.z-foot.z,box.hi.y-foot.y}));
            }
            for(int h=0;h<2;++h) {
                const auto index=(remote?0:jointCount)+8+4*h;
                const auto& m=pose[index];
                const auto turn=glm::transpose(glm::mat3(pose[index-1]))*glm::mat3(m);
                const float angle=std::acos(std::clamp(.5f*(turn[0][0]+turn[1][1]+turn[2][2]-1.f),-1.f,1.f));
                if(!std::isfinite(angle))throw std::runtime_error("Invalid wrist");
                bend=std::max(bend,angle);
                auto world=[&](vec3 point) {
                    auto q=vec3(m*glm::vec4(point,1));
                    if(!remote)q.z+=bodyShift(p,0);
                    return root+vec3(c*q.x-s*q.z,q.y,s*q.x+c*q.z);
                };
                const auto& bind=scene.bind[int(role)];
                // The long fingers amplify rotation even with a steady wrist.
                const auto tip=world(alien?vec3(h?.344f:-.344f,.370f,-.130f):
                    vec3(h?.217f:-.217f,.709f,-.095f));
                const auto wrist=world(xyz(bind[8+4*h]));
                const auto elbow=vec3(pose[index-1]*glm::vec4(xyz(bind[7+4*h]),1));
                if(j>1) {
                    tipStep=std::max(tipStep,glm::distance(tip,lastTip[h]));
                    wristStep=std::max(wristStep,glm::distance(wrist,lastWrist[h]));
                    elbowStep=std::max(elbowStep,glm::distance(elbow,lastElbow[h]));
                }
                lastTip[h]=tip;
                lastWrist[h]=wrist;
                lastElbow[h]=elbow;
                float heel=10,pad=10;
                for(auto point:hands[h]) {
                    auto pos=world(point);
                    float x=std::max(box.lo.x-pos.x,pos.x-box.hi.x);
                    float z=std::max(box.lo.z-pos.z,pos.z-box.hi.z);
                    float y=pos.y-box.hi.y;
                    if(!std::isfinite(x+y+z))throw std::runtime_error("Invalid hand");
                    penetration=std::max(penetration,-std::max({x,y,z}));
                    // A fingertip grazing the lid cannot support the vault.
                    // Separate the heel and fingertips in the open bind pose.
                    const float d=glm::length(vec3(std::max(x,0.f),y,std::max(z,0.f)));
                    if(point.y>(alien?.565f:.793f))heel=std::min(heel,d);
                    if(point.y<(alien?.472f:.763f))pad=std::min(pad,d);
                }
                if(j>=13&&j<=17) {
                    gap=std::max({gap,heel,pad});
                    plantBend=std::max(plantBend,angle);
                    if(j==13)hold[h]=wrist;
                    drift=std::max(drift,glm::distance(wrist,hold[h]));
                }
            }
        }
    }
    std::cout<<"Vault hands, penetration "<<penetration<<", gap "<<gap<<", drift "<<drift
             <<", wrist radians "<<bend<<", planted "<<plantBend
             <<", step at wrist "<<wristStep<<", elbow "<<elbowStep<<", fingertip "<<tipStep<<", leg penetration "<<legCut<<'\n';
    if(legCut>.01f)throw std::runtime_error("Leg crossed the vault edge");
    if(tipStep>(alien?.235f:.18f)||elbowStep>(alien?.215f:.16f)||wristStep>(alien?.21f:.17f))
        throw std::runtime_error("Vault arm snapped");
    if(bend>2.25f||plantBend>1.49f)throw std::runtime_error("Wrist folded on the climb");
    if(penetration>.01f||gap>.012f||drift>.012f)throw std::runtime_error("Missed vault edge");
}

void checkSensor(const Scene& scene,const World& w) {
    View v{};
    v.seat=1;
    v.observer=true;
    v.match.phase=Phase::Hunt;
    v.match.players[1].role=Role::Alien;
    auto& k=v.match.players[0];
    k.active=k.grounded=true;
    k.role=Role::Cyborg;
    k.feet={1.8f,3.6f,-2};
    float miss=0,wrist=0,motion=0;
    for(float pitch:{-1.4f,0.f,1.4f})for(float speed:{0.f,4.25f})for(float low:{0.f,1.f}) {
        k.pitch=pitch;k.velocity.z=-speed;
        k.crouched=low>0;
        v.remoteLow=low;
        for(int n=0;n<4;++n) {
            v.stride=1.5707963f*n;
            v.gait={};
            vec3 prior{};
            for(int j=0;j<=100;++j) {
                v.remoteAim=j*.01f;
                advanceStride(v,scene.bind,w,dt);
                Matrices a{};
                animate(a,scene.bind,v,w);
                const vec3 tip(a[12]*glm::vec4(.217f,.709f,-.095f,1));
                const vec3 target(a[4]*glm::vec4(.068f,1.635f,-.110f,1));
                if(j==100)miss=std::max(miss,distance(tip,target));
                if(j)motion=std::max(motion,distance(prior,tip));
                prior=tip;
                for(int hand:{8,12}) {
                    const auto m=transpose(glm::mat3(a[hand-1]))*glm::mat3(a[hand]);
                    const float turn=.5f*(m[0][0]+m[1][1]+m[2][2]-1);
                    if(!std::isfinite(turn+tip.x+tip.y+tip.z))throw std::runtime_error("Invalid sensor pose");
                    wrist=std::max(wrist,std::acos(std::clamp(turn,-1.f,1.f)));
                }
            }
        }
    }
    std::cout<<"Sensor gesture, gap "<<miss<<", fingertip step "<<motion<<", wrist radians "<<wrist<<'\n';
    if(miss>.004f || motion>.05f || wrist>1.82f)throw std::runtime_error("Glove missed sensor or twisted");
}

void checkInterruptedReach(const Scene& scene,const World& world) {
    // In the reach replay a player turns 124 degrees away and back in
    // two ticks. The eyes follow input immediately. The hand should only
    // be releasing the previous reach during those two ticks.
    for(int seat:{0,1}) {
        View v{};
        v.seat=seat;
        v.match.phase=Phase::Hunt;
        auto& c=v.match.players[0];
        auto& a=v.match.players[1];
        a.role=Role::Alien;
        c.role=Role::Cyborg;
        c.active=a.active=c.grounded=a.grounded=true;
        c.feet={2.277f,3.6f,-1.68f};c.yaw=-.97738f;
        a.feet={1.331f,3.6f,-2.32f};
        vec3 previous{};
        for(int tick=0;tick<=23;++tick) {
            auto now=v.match;
            ++now.tick;
            auto& player=now.players[1];
            player.yaw=tick==10?0.f:2.16421f;
            player.reachAge=tick<10?tick:tick-10;
            updateGestures(v,now,dt,world);
            v.match=now;
            v.yaw=v.match.players[seat].yaw;
            v.seconds=dt*now.tick;
            advanceStride(v,scene.bind,world,dt);
            Matrices pose{};
            animate(pose,scene.bind,v,world);
            const auto& hand=pose[(seat?jointCount:0)+(v.contactSide>0?12:8)];
            const auto tip=vec3(hand*glm::vec4(.344f*v.contactSide,.37f,-.13f,1));
            if(tick && !(distance(previous,tip)<.21f))
                throw std::runtime_error("A cancelled reach whipped the wrist around");
            previous=tip;
        }
        if(v.contactReach>.88f)throw std::runtime_error("Full extension outside contact range");
    }
}
void checkContact(const Scene& scene,const World& w) {
    float miss=0,jump=0;
    for(int side:{-1,1})for(int seat:{0,1})for(bool low:{false,true}) {
        View v{};
        v.observer=true;
        v.seat=seat;
        v.match.phase=Phase::Hunt;
        auto& k=v.match.players[0];
        auto& m=v.match.players[1];
        k.role=Role::Cyborg;
        m.role=Role::Alien;
        k.active=m.active=k.grounded=m.grounded=true;
        k.feet={1.8f+.065f*side,3.6f,-2.01f};
        m.feet={1.8f,3.6f,-1.2f};
        m.crouched=low;
        m.reachAge=reachTicks;
        (seat?v.localLow:v.remoteLow)=float(low);
        v.contactReach=1;
        vec3 prior{};
        for(int i=0;i<=128;++i) {
            // Full turn during a crouch, including front-to-back crossings.
            k.yaw=i*6.2831853f/128.f;
            k.crouched=i>32;
            (seat?v.remoteLow:v.localLow)=std::clamp((i-32)/48.f,0.f,1.f);
            auto now=v.match;
            ++now.tick;
            updateGestures(v,now,dt,w);
            v.match=now;
            advanceStride(v,scene.bind,w,dt);
            Matrices a{};
            animate(a,scene.bind,v,w);
            if(v.contactSide!=side) throw std::runtime_error("Leading hand changed during contact");
            const auto& hand=a[(seat?jointCount:0)+(side>0?12:8)];
            const auto& chest=a[(seat?0:jointCount)+2];
            const vec3 tip=xyz(m.feet)+vec3(hand*glm::vec4(.344f*side,.370f,-.130f,1));
            if(i)jump=std::max(jump,distance(tip,prior));
            prior=tip;
            const auto d=tip-xyz(k.feet);
            const float co=std::cos(k.yaw),si=std::sin(k.yaw);
            const vec3 q=vec3(inverse(chest)*glm::vec4(co*d.x+si*d.z,d.y,-si*d.x+co*d.z,1));
            if(!std::isfinite(q.x+q.y+q.z))throw std::runtime_error("Invalid hand transform");
            const float radial=std::hypot(q.x/.211f,(q.z+.014f)/.131f);
            miss=std::max(miss,std::hypot(q.y-1.393f,.211f*(radial-1)));
        }
    }
    std::cout<<"Shoulder contact, metres of error "<<miss<<", fingertip travel per tick "<<jump<<'\n';
    if(miss>.002f||jump>.035f) throw std::runtime_error("Contact separated from the jacket");
}

// At a stop, the foremost foot takes the load. Check both the raised
// heel and the tip of the trailing toes on the actual animated mesh.
void checkPlant(const World& world,const Scene& scene) {
    const auto draw=scene.draws[AlienBody];
    const auto& bind=scene.bind[int(Role::Alien)];
    std::vector<Vertex> soles;
    for(unsigned i=draw.first;i<draw.first+draw.count;i+=27) {
        const auto& point=scene.vertices[scene.indices[i]];
        if(point.position.y<.16f)soles.push_back(point);
    }
    for(int side:{-1,1})for(bool low:{false,true}) {
        View v{};v.observer=true;
        auto& m=v.match;
        m.phase=Phase::Hunt;
        auto& k=m.players[0];auto& a=m.players[1];
        a.active=k.active=a.grounded=k.grounded=true;
        a.role=Role::Alien;k.role=Role::Cyborg;
        a.feet={1.8f,3.6f,-1.2f};k.feet={1.8f,3.6f,-2.01f};
        a.crouched=low;v.remoteLow=float(low);
        advanceStride(v,scene.bind,world,dt);
        const int lead=side>0?1:0;
        v.gait[1].feet[lead].sole.z=-.231f;
        v.gait[1].feet[1-lead].sole.z=.06f;
        v.contactReach=1;
        vec3 planted{};
        float lift=0;
        for(int tick=-9;tick<=18;++tick) {
            if(tick==0){m.winner=1;m.outcome=Outcome::Contact;m.phase=Phase::Result;}
            v.finishAge=tick<0?2.f:tick*dt;
            advanceStride(v,scene.bind,world,dt);
            Matrices pose{};
            animate(pose,scene.bind,v,world);
            const int bone=16+4*lead;
            const vec3 toe=vec3(pose[bone]*glm::vec4(xyz(bind[bone]),1));
            if(tick<0)continue;
            if(!tick)planted=toe;
            if(v.gait[1].lead!=side||distance(toe,planted)>.005f)
                throw std::runtime_error("Lost the leading foot during contact");
            float ground[2]{1,1};
            for(const auto& p:soles) {
                const int foot=p.position.x>0;
                ground[foot]=std::min(ground[foot],skin(pose,p).y);
            }
            if(std::min(ground[0],ground[1])<-.005f||ground[lead]>.008f||
               (tick<=4&&ground[1-lead]>.008f))
                throw std::runtime_error("Missed the deck at contact");
            lift=std::max(lift,ground[1-lead]);
        }
        if(lift<.045f)throw std::runtime_error("Missing recovery step");
        auto blocked=world;
        blocked.solids.push_back({{1.45f,3.6f,-1.87f},{2.15f,4.16f,-1.5f}});
        v.finishAge=0;
        if(planStride(v,1,bind,blocked).lead)
            throw std::runtime_error("Stepped through cover");
    }
}

void checkKneel(const World& w,const Scene& scene) {
    const auto& bind=scene.bind[int(Role::Cyborg)];
    const auto draw=scene.draws[CyborgBody];
    std::vector<Vertex> sample;
    for(auto i=draw.first;i<draw.first+draw.count;i+=19) {
        const auto& vertex=scene.vertices[scene.indices[i]];
        if(vertex.position.y<.63f)sample.push_back(vertex);
    }
    // Both sides and both starting heights. The trailing boot must stay on
    // this side of a wall or change of level, even during the swing.
    for(int obstruction:{0,1,2})for(int side:{1,-1})for(bool low:{false,true}) {
        auto stage=w;
        if(obstruction)stage.solids.push_back({{1,3.6f,-2.83f},{2.5f,obstruction==1?5.f:3.699f,-2.34f}});
        View v{};
        v.observer=true;v.contactSide=side;v.finishAge=0;
        v.match.phase=Phase::Result;v.match.outcome=Outcome::Contact;v.match.winner=0;
        auto& a=v.match.players[0];auto& k=v.match.players[1];
        a.active=k.active=a.grounded=k.grounded=true;
        k.role=Role::Cyborg;k.feet={1.8f,3.6f,-2.01f};k.yaw=3.14159265f;
        a.role=Role::Alien;a.feet={1.8f,3.6f,-1.2f};
        k.crouched=low;v.remoteLow=float(low);
        const int toe=side>0?20:16;
        for(int i=0;i<=90;++i) {
            v.finishAge=v.seconds=i*dt;
            advanceStride(v,scene.bind,stage,dt);
            Matrices pose{};
            animate(pose,scene.bind,v,stage);
            const auto rear=vec3(pose[toe]*glm::vec4(xyz(bind[toe]),1));
            if(obstruction&&rear.z>.27f)throw std::runtime_error("Trailing boot inside wall or step");
            if(obstruction)continue;
            float cap=10,sole=10;
            for(const auto& p:sample) {
                const float h=skin(pose,p).y;
                if(!std::isfinite(h)||h<-.006f)throw std::runtime_error("Kneeling below the deck");
                if(p.position.x*side>0) {
                    if(p.position.y<.18f)sole=std::min(sole,h);
                    if(p.position.y>.31f)cap=std::min(cap,h);
                }
            }
            if(i>=52&&(sole>.012f||cap>.014f))throw std::runtime_error("Floating knee or trailing toe");
        }
    }
}

// A second action during pickup used to zero the first gesture instantly,
// moving the leading wrist nearly a metre in a single fixed step.
void checkTransfer(const World& w,const Scene& scene,Role role) {
    for(bool decoy:{false,true}) {
        View v{};
        v.body=v.connected=true;
        v.match=newMatch(w);
        v.match.phase=Phase::Hunt;
        auto& p=v.match.players[0];
        p.active=p.grounded=true;
        p.feet={-2,0,12.4f};
        p.role=role;
        p.deployed=decoy;
        v.observed[0]=decoy?2:0;
        v.match.players[1].role=role==Role::Alien?Role::Cyborg:Role::Alien;
        Matrices pose{};
        vec3 previous{};
        for(int tick=-1;tick<=25;++tick) {
            auto next=v.match;
            ++next.tick;
            auto& self=next.players[0];
            if(tick==0) {self.carrying=true;next.pickupOwner[0]=0;}
            if(tick==25) {
                self.carrying=false;
                if(decoy) {self.spare=Spare::Lure;self.lure=lureTicks;self.lureOrigin=self.feet;}
                else {self.deployed=true;self.shelter={-2,0,10.35f};}
            }
            updateGestures(v,next,dt,w);
            v.match=next;
            v.seconds=next.tick*dt;
            advanceStride(v,scene.bind,w,dt);
            animate(pose,scene.bind,v,w);
            const auto wrist=vec3(pose[jointCount+12]*glm::vec4(xyz(scene.bind[int(role)][12]),1));
            if(tick==25 && (glm::distance(wrist,previous)>.04f || gear::transfer(v,0)<.99f))
                throw std::runtime_error("Placement interrupted a pickup in flight");
            previous=wrist;
        }
    }
}

void checkEquipment(const Scene& scene,Role role) {
    Hunter h{};
    h.role=role;
    for(int tick:{0,9,17,28,39,60}) {
        h.lure=lureTicks-tick;
        auto check=[&](bool decoy,Asset asset,const glm::mat4& matrix) {
            const auto range=scene.draws[asset];
            if(!range.count)throw std::runtime_error("Empty equipment mesh");
            for(auto i=range.first;i<range.first+range.count;++i) {
                const auto& vertex=scene.vertices[scene.indices[i]];
                const auto p=vec3(matrix*glm::vec4(xyz(vertex.position),1));
                if(decoy) {
                    if(p.y<-.001f || p.y>.25f || std::hypot(p.x,p.z)>.28f)
                        throw std::runtime_error("Decoy hit ground or exceeded its footprint");
                } else if(std::abs(p.x)>1.201f || std::abs(p.z)>.376f || p.y<-.001f || p.y>1.651f)
                    throw std::runtime_error("Shelter hardware outside the collision shape");
            }
        };
        gear::shelter(h,float(tick)/60.f,[&](Asset a,const glm::mat4& m,float,float){check(false,a,m);});
        gear::decoy(h,{},[&](Asset a,const glm::mat4& m,float,float){check(true,a,m);});
    }
}

// A wrist attachment can still leave every finger open. Inspect the cooked
// skin in the local frame of each rendered shell. The four rows of pads and
// the opposing thumb must approach the stem from several sides.
void checkClosedHands(const Scene& scene,const World& world) {
    View v{};
    v.match=newMatch(world);
    v.match.phase=Phase::Hunt;
    v.match.wild=true;
    for(auto& p:v.match.players)p.active=true;
    const auto& bind=scene.bind[1];
    for(bool sail:{false,true})for(int eye:{0,1}) {
        v.match.roster.sail=sail;
        v.seat=eye;
        auto& hunter=v.match.players[1];
        hunter.pack.bond=eye?Bond::None:Bond::Power;
        hunter.pitch=eye?0.f:.29f;
        Matrices pose{};
        animate(pose,scene.bind,v,world);
        const auto* palette=pose.data()+(eye?jointCount:0);
        const auto draw=scene.draws[sail?SailBody:AlienBody];
        const float grasp=gear::grasp(v,1);
        int count=0;
        gear::carried(v,1,bind,palette,glm::mat4(1),[&](Asset part,const glm::mat4& prop,float,float) {
            if(part!=Spur && part!=Undertide)return;
            const unsigned joint=count++?12:8;
            const auto local=glm::inverse(prop)*palette[joint];
            const float scale=length(vec3(prop[2]));
            // Match the unobstructed camp view at the default vertical FOV.
            // The hand and crest must stay on their own side of centre.
            auto inFrame=[&](vec3 p) {
                if(!eye)return;
                p.z+=bodyShift(hunter,0);
                const float half=-p.z*std::tan(glm::radians(v.fov*.5f));
                const float x=(joint==8?-p.x:p.x)/(half*1.567f);
                const float y=(eyeStanding-p.y)/half;
                if(!(x>.23f && x<1.f && y>-.35f && y<1.f))
                    throw std::runtime_error("Grip cropped or obstructing the centre");
            };
            const auto shell=scene.draws[part];
            for(unsigned i=shell.first;i<shell.first+shell.count;i+=7) {
                auto point=xyz(scene.vertices[scene.indices[i]].position);
                inFrame(vec3(prop*glm::vec4(point,1)));
            }
            constexpr float row[]{-.056f,-.018f,.023f,.065f,.087f};
            unsigned coverage[5]{};
            for(unsigned i=draw.first;i<draw.first+draw.count;i+=5) {
                const auto& sample=scene.vertices[scene.indices[i]];
                if((sample.joints&255)!=joint || (sample.weights&255)!=255 || !gripIndex(sample))continue;
                const auto point=glm::vec4(xyz(gripPosition(scene,sample,grasp)),1);
                inFrame(vec3(palette[joint]*point));
                const auto p=vec3(local*point)*scale;
                const float r=std::hypot(p.x,p.y);
                if(!std::isfinite(r+p.z) || (std::abs(p.z)<.092f && r<.026f))
                    throw std::runtime_error("Finger crossed the grip");
                if(r>.038f)continue;
                const auto sector=unsigned((std::atan2(p.y,p.x)/gear::tau+1.f)*8)&7;
                for(unsigned k=0;k<5;++k)if(std::abs(-p.z-row[k])<.014f)coverage[k]|=1u<<sector;
            }
            for(auto mask:coverage)if(std::popcount(mask)<5)
                throw std::runtime_error("Open hand or misplaced shell grip");
        });
        if(count!=2)throw std::runtime_error("Expected a shell in each hand");

        // A clear first-person view can still put the opponent's fists at
        // eye level or tuck the trailing elbow inside the torso at speed.
        if(!eye) {
            auto running=v;
            auto& a=running.match.players[1];
            a.pitch=0;a.velocity.z=-6.6f;a.grounded=true;
            for(int step=0;step<32;++step) {
                running.stride=gear::tau*step/32.f;
                Matrices bones{};
                animate(bones,scene.bind,running,world);
                const auto joint=[&](int j){return vec3(bones[j]*glm::vec4(xyz(bind[j]),1));};
                for(int j:{8,12}) {
                    const float side=j==8?-1.f:1.f;
                    if(joint(j-1).x*side<.246f || joint(j).y>joint(j-2).y+.012f)
                        throw std::runtime_error("Alien carry crossed the ribs or rose past the shoulder");
                }
            }
        }

        // Walk the full pickup, including the short transitions. A rigid
        // stem cannot shrink as the hand releases it or comes back up.
        for(int tick=0;tick<=41;++tick) {
            v.hands[1].collect=std::max(0.f,1-tick*dt/.68f);
            const auto amount=gear::grasp(v,1);
            int held=0;
            gear::carried(v,1,bind,palette,glm::mat4(1),[&](Asset part,const glm::mat4& m,float,float) {
                if(part!=Spur && part!=Undertide)return;
                const float size=held++?.877f:.841f;
                if(amount>-.999f || std::abs(length(vec3(m[2]))-size)>.001f)
                    throw std::runtime_error("Loose grip during pickup");
            });
            if((tick==20 && (held || amount!=0.f)) || ((tick==0||tick==41) && held!=2))
                throw std::runtime_error("Hand did not release and recover");
        }
    }
}

// The two cameras carry the same rigid piece on the animated hand or cuff.
// Standing near cover changes its angle, never its physical dimensions.
void checkCarried(const Scene& scene,const World& world,Role role) {
    View v{};
    v.match=newMatch(world);
    v.match.phase=Phase::Hunt;
    const bool alien=role==Role::Alien;
    const int seat=alien?1:0;
    const auto& bind=scene.bind[seat];
    for(auto& p:v.match.players)p.active=true;
    for(int eye:{0,1})for(float pitch:{-.77f,0.f,.81f}) {
        v.seat=eye;
        auto& owner=v.match.players[seat];
        owner.pitch=pitch;
        std::array<float,2> scales{};
        for(float room:{1.f,.5f,.0f}) {
            v.gait[seat].armRoom=room;
            Matrices pose{};
            animate(pose,scene.bind,v,world);
            auto* palette=pose.data()+(eye==seat?jointCount:0);
            int n=0;
            gear::carried(v,seat,bind,palette,glm::mat4(1),[&](Asset a,const glm::mat4& m,float,float) {
                if(n==2||a!=(alien?Spur:Prism)||!scene.draws[a].count)throw std::runtime_error("Hunter gear assignment");
                const auto joint=n?12:8;
                const auto wrist=vec3(palette[joint]*glm::vec4(xyz(bind[joint]),1));
                const auto scale=glm::length(vec3(m[2]));
                const auto offset=vec3(m[3])-wrist;
                if(!std::isfinite(glm::determinant(m))||
                   (alien?distance(offset,glm::mat3(palette[joint])*gear::gloveSocket(n?1.f:-1.f))>.001f:
                          length(offset)>.08f))
                    throw std::runtime_error("Detached hunter gear");
                if(room==1.f)scales[n]=scale;
                if(scale<.8f||std::abs(scales[n]-scale)>.001f)
                    throw std::runtime_error("Gear changed size near cover");
                ++n;
            });
            if(n!=(alien?2:1))throw std::runtime_error("Missing wrist gear");
        }
        owner.vault=vaultTicks/2;
        if(gear::carryWeight(v,seat)!=0)throw std::runtime_error("Gear stayed out during vault");
        owner.vault=0;
    }
}

// Inspect the actual game rig from the first-person and the rival cameras.
// The island uses a second glove, moving ring and independent forearm plates.
void checkIslandGear(const Scene& scene,const World& world) {
    View v{};
    v.match=newMatch(world);
    v.match.phase=Phase::Hunt;
    v.match.wild=true;
    for(auto& p:v.match.players)p.active=true;
    float miss=0;
    for(auto bond:{Bond::None,Bond::Power,Bond::Stealth})for(int eye:{0,1})for(float lift:{0.f,1.f})
    for(float pitch:{-.69f,0.f,.74f})for(float room:{1.f,.4f})for(int side:{0,-1,1}) {
        v.seat=eye;
        v.localAim=v.remoteAim=lift;
        // The close guard used to overwrite the two-hand solution and
        // pull the support glove through the prop. Include both shoulders.
        auto& c=v.match.players[0];
        c.yaw=0;c.pack.wound=side?78:0;
        v.match.players[1].feet=c.feet;
        v.match.players[1].feet.z-=1.53f;
        v.contactSide=side<0?-1.f:1.f;
        v.gait[0].guard=v.contactReach=side?1.f:0.f;
        v.gait[0].reaction=side?1.f:0.f;
        for(int i:{0,1}) {
            v.match.players[i].pitch=pitch;
            v.match.players[i].pack.bond=bond;
            v.gait[i].armRoom=room;
        }
        const bool evolved=bond==Bond::Power,hushed=bond==Bond::Stealth;
        Matrices pose{};
        animate(pose,scene.bind,v,world);
        for(int i:{0,1}) {
            auto* matrix=pose.data()+(eye==i?jointCount:0);
            const auto& bind=scene.bind[i];
            auto joint=[&](int j){return vec3(matrix[j]*glm::vec4(xyz(bind[j]),1));};
            std::array<int,AssetCount> count{};
            gear::carried(v,i,bind,matrix,glm::mat4(1),[&](Asset part,const glm::mat4& m,float,float) {
                float expected=1.f;
                if(part==Sundial&&count[Sundial])expected=.782f;
                if(part==Spur||part==Undertide)expected=count[part]?.877f:.841f;
                if(part==Nacre) {
                    const int perHand=hushed?3:2;
                    const int order=count[Nacre]%perHand;
                    const float wrist=count[Nacre]<perHand?.841f:.877f;
                    expected=wrist*(hushed&&order==0?.73f:order==perHand-1?1.f:.86f);
                }
                if(!scene.draws[part].count||!std::isfinite(glm::determinant(m))||
                   std::abs(glm::determinant(m)-expected*expected*expected)>.0005f)
                    throw std::runtime_error("Island equipment changed scale");
                if(part==Spur||part==Undertide) {
                    const int j=count[part]?12:8;
                    const auto offset=glm::mat3(matrix[j])*gear::gloveSocket(count[part]?1.f:-1.f);
                    if(distance(vec3(m[3]),joint(j)+offset)>.001f)
                        throw std::runtime_error("Shell slid out of the palm");
                }
                if(part==Ravel && distance(vec3(m[3]),joint(count[Ravel]?12:8))>.003f)
                    throw std::runtime_error("Detached shell plate");
                ++count[part];
            });
            if(i==0) {
                if(count[Orrery]!=1||count[Sundial]!=1+int(hushed)||count[Corolla]!=int(evolved))
                    throw std::runtime_error("Incomplete prism assembly");
                const auto offset=gear::orreryPose(v,0).offset(-.146f,.026f,.215f);
                miss=std::max(miss,distance(joint(12)+offset,joint(8)));
            } else if(count[Nacre]!=(hushed?6:4)||count[Ravel]!=2||count[evolved?Undertide:Spur]!=2)
                throw std::runtime_error("Incomplete spur assembly");
        }
    }
    std::cout<<"Prism wrist separation error, metres "<<miss<<'\n';
    if(miss>.006f)throw std::runtime_error("Supporting hand lost the prism");
}

// Verify real wrist positions from both seats. A confirmed trace is
// separate from holding the sensor button, and a pulse cancels it.
void checkFeedback(const Scene& scene,const World& world,Role role) {
    for(int seat:{0,1}) {
        View v{};
        v.seat=seat;
        v.match.phase=Phase::Hunt;
        const int k=role==Role::Alien?1-seat:seat;
        auto& me=v.match.players[seat];
        me.grounded=me.active=true;
        me.role=role;
        me.feet={1.8f,3.6f,-2};
        v.match.players[1-seat].role=role==Role::Alien?Role::Cyborg:Role::Alien;
        const auto& bind=scene.bind[int(role)];
        auto previous=vec3{};
        for(int tick=0;tick<=117;++tick) {
            Match next=v.match;
            ++next.tick;
            auto& self=next.players[seat];
            self.velocity=tick<5?Vec3{4.19f,0,.19f}:Vec3{};
            self.yaw=tick<11?2.31f:2.25f;
            next.players[k].focus=tick>=22&&tick<48?.49f:0.f;
            if(tick>=48)next.players[1-k].pulse=veilCycle-(tick-48);
            if(tick>=72) {self.recalled=true;self.escape=escapeWindow-(tick-72);}
            updateGestures(v,next,dt,world);
            v.match=next;
            v.seconds=next.tick*dt;
            v.localStride=5.12f;
            v.localAim=sensorLift(v.localAim,seat==k&&tick>=13&&tick<=48,dt);
            advanceStride(v,scene.bind,world,dt);
            Matrices pose{};
            animate(pose,scene.bind,v,world);
            const auto wrist=[&](int j){return vec3(pose[jointCount+j]*glm::vec4(xyz(bind[j]),1));};
            const auto left=wrist(8);
            if(tick==5&&distance(left,previous)>.138f)throw std::runtime_error("Arm snapped on stop");
            if(tick==21&&v.tracing!=0)throw std::runtime_error("Button hold revealed an unconfirmed trace");
            if(tick==44&&(left.y<1.24f||left.z>-.34f||left.x>-.155f))
                throw std::runtime_error("Tracking gesture missing or obscuring the centre");
            if(tick==48&&v.focusLight!=0)throw std::runtime_error("Trace illuminated a veiled rival");
            if(tick==66&&v.tracing!=0)throw std::runtime_error("Trace failed to clear");
            if(tick==91&&(wrist(12).y<1.26f||wrist(12).x<.127f))
                throw std::runtime_error("Missing return gesture");
            previous=left;
        }
    }
}

// At rest the weight can shift between planted feet. Starting a vault
// while standing up must not bypass the torso's crouch transition.
void checkRest(const World& w,const Scene& scene,Role role) {
    View v{};
    v.seat=1;
    v.match=newMatch(w);v.match.phase=Phase::Hunt;
    auto& p=v.match.players[0];
    p.role=role;p.active=true;
    v.match.players[1].role=role==Role::Alien?Role::Cyborg:Role::Alien;
    p.feet={11.546512f,0,-16.858658f};p.yaw=4.73672f;
    const auto& bind=scene.bind[int(role)];
    Matrices pose{};
    auto where=[&](int j){return vec3(pose[j]*glm::vec4(xyz(bind[j]),1));};
    vec3 toe[2]{},head{};
    float travel=0;
    for(int i=0;i<=360;++i) {
        v.seconds=i*dt;
        advanceStride(v,scene.bind,w,dt);
        animate(pose,scene.bind,v,w);
        if(!i){toe[0]=where(16);toe[1]=where(20);head=where(4);}
        if(distance(toe[0],where(16))>.002f||distance(toe[1],where(20))>.002f)
            throw std::runtime_error("The resting stance moved a planted foot");
        travel=std::max(travel,distance(head,where(4)));
    }
    if(travel<.012f||travel>.09f)throw std::runtime_error("Unnatural weight shift");
    v.remoteLow=1;
    for(int i=0;i<16;++i)advanceStride(v,scene.bind,w,dt);
    v.remoteLow=.75f;
    advanceStride(v,scene.bind,w,dt);
    if(!vaultTarget(w,v.match,0,p,p.vaultTo))throw std::runtime_error("Missing test surface");
    p.vaultFrom=p.feet;p.vault=vaultTicks-1;p.grounded=false;
    const float low=v.gait[0].low;
    v.remoteLow=.57f;
    advanceStride(v,scene.bind,w,dt);
    if(low-v.gait[0].low>.091f)throw std::runtime_error("Stood up in one frame at vault entry");
}

void checkGuardedRecall(const World& w,const Scene& scene) {
    for(int side:{-1,1}) {
        View v{};
        v.seat=0;
        v.match.phase=Phase::Hunt;
        v.contactReach=.87f;
        v.contactSide=side;
        v.localAim=1;
        auto& p=v.match.players[0];
        auto& other=v.match.players[1];
        p.role=Role::Cyborg;other.role=Role::Alien;
        p.active=p.grounded=p.aiming=other.active=other.grounded=true;
        p.feet={1.8f,3.6f,-2.f};
        other.feet={1.8f,3.6f,-2.86f};
        auto finger=[&] {
            advanceStride(v,scene.bind,w,dt);
            Matrices pose{};
            animate(pose,scene.bind,v,w);
            return vec3(pose[jointCount+12]*glm::vec4(.217f,.709f,-.095f,1));
        };
        auto last=finger();
        for(int tick=0;tick<16;++tick) {
            auto m=v.match;
            ++m.tick;
            m.players[0].recalled=true;
            m.players[0].feet={-10,0,17};
            m.players[0].escape=escapeWindow-tick;
            updateGestures(v,m,dt,w);
            v.match=m;
            v.localAim=sensorLift(v.localAim,tick==0,dt);
            const auto tip=finger();
            if(distance(last,tip)>.16f || -tip.z-bodyShift(p,0)<.156f)
                throw std::runtime_error("Glove crossed the view on a guarded recall");
            last=tip;
        }
    }
}

void checkRecall(const World& w,const Scene& scene,Role role) {
    View v{};
    v.match.phase=Phase::Hunt;
    v.match.players[0].role=role==Role::Alien?Role::Cyborg:Role::Alien;
    auto& p=v.match.players[1];
    p.role=role;
    p.active=p.grounded=true;
    p.feet={1.8f,1.8f,6};
    p.velocity.z=-5.7f;
    v.stride=1.73f;
    advanceStride(v,scene.bind,w,dt);
    Matrices before{},after{};
    animate(before,scene.bind,v,w);
    auto m=v.match;
    m.tick++;
    auto& r=m.players[1];
    r.recalled=true;
    r.feet={-10,0,17};
    r.velocity={};
    updateGestures(v,m,dt,w);
    v.match=m;
    v.stride=0;
    advanceStride(v,scene.bind,w,dt);
    animate(after,scene.bind,v,w);
    for(unsigned j=0;j<jointCount;++j)
        if(before[j]!=after[2*jointCount+j])throw std::runtime_error("Recall changed the departure pose");
}
} // namespace

int main(int argc,char** argv) try {
    auto path=argc>1?argv[1]:"out/bin/data/station.utw";
    const auto w=readWorld(path);
    const auto scene=readScene(path,w.fingerprint);
    checkBank(w,scene);
    checkIslandGear(scene,w);
    checkClosedHands(scene,w);
    checkFace(scene);
    checkContact(scene,w);
    checkInterruptedReach(scene,w);
    checkPlant(w,scene);
    checkKneel(w,scene);
    checkSensor(scene,w);
    checkGuardedRecall(w,scene);
    for(auto role:{Role::Cyborg,Role::Alien}) {
        Stats s;
        for(int leg:{0,1})checkGait(w,scene,role,leg,s);
        checkVault(scene,w,role);
        checkRest(w,scene,role);
        checkRecall(w,scene,role);
        checkFeedback(scene,w,role);
        checkTransfer(w,scene,role);
        checkEquipment(scene,role);
        checkCarried(scene,w,role);
        checkSideStep(w,scene,role);
        std::cout<<(role==Role::Cyborg?"Kestrel":"Mantle")<<", "<<s.samples
            <<" samples. Metres of drift "<<s.drift<<", penetration "<<s.below
            <<", gap "<<s.gap<<", knee movement "<<s.knee<<'\n';
        if(s.drift>.01f || s.below>.012f || s.gap>.014f || s.knee>.10f)
            throw std::runtime_error("Foot contact or joint continuity regressed");
    }
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
