#include "motion.hpp"
#include <algorithm>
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
    checkFace(scene);
    for(auto role:{Role::Cyborg,Role::Alien}) {
        Stats s;
        for(int leg:{0,1})checkGait(w,scene,role,leg,s);
        checkRecall(w,scene,role);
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
