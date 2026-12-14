#pragma once
#include "undertow/content.hpp"
#include <algorithm>
#include <cmath>
#include <glm/glm.hpp>
#include <map>
#include <stdexcept>

namespace undertow {
// A one-metre grid indexes the actual emissive surfaces authored in Blender.
// Store an offset/count and a variable list in one point-loaded float image.
// No nearest-light cap. Every source affecting a cell survives the boundary.
struct LampField {
    using V=glm::vec3;
    using Entry=glm::vec4;
    static constexpr unsigned width=512;
    static constexpr glm::ivec3 dimensions{96,32,64};
    static constexpr glm::vec3 origin{-64,-4,-32};
    static constexpr float scale=1.f;
    struct Lamp {
        V center,extent;
        float reach;
        unsigned kind;
    };
    std::vector<Lamp> lamps;
    std::vector<Entry> data;
    static constexpr unsigned address(int x,int y,int z) {
        return (y*dimensions.z+z)*dimensions.x+x;
    }
    explicit LampField(const Scene& scene) {
        extract(scene);
        index();
    }
private:
    // UV seams and hard normals can split a glass surface into many
    // coincident vertices. Weld them for connectivity only, at 0.1 mm.
    void extract(const Scene& scene) {
        std::map<std::array<int,4>,unsigned> welded;
        std::vector<unsigned> parent;
        const auto root=[&](unsigned n) {
            while(parent[n]!=n) {
                parent[n]=parent[parent[n]];
                n=parent[n];
            }
            return n;
        };
        const auto draw=scene.draws[Station];
        for(auto i=draw.first;i<draw.first+draw.count;i+=3) {
            const auto& first=scene.vertices[scene.indices[i]];
            const auto k=first.material;
            if(k!=7&&k!=8&&k!=38&&k!=47&&k!=62)continue;
            // The thin gold line within an arch is decorative inlay.
            if(k==38&&((first.color>>8)&255)<202)continue;
            unsigned id=0;
            for(int j=0;j<3;++j) {
                const auto& v=scene.vertices[scene.indices[i+j]].position;
                auto units=[](float f){return int(std::lround(f*10000.f));};
                const std::array<int,4> key{units(v.x),units(v.y),units(v.z),int(k)};
                auto [it,fresh]=welded.try_emplace(key,unsigned(parent.size()));
                if(fresh)parent.push_back(it->second);
                const auto n=root(it->second);
                if(!j)id=n;
                else if(id!=n) {
                    parent[std::max(id,n)]=std::min(id,n);
                    id=std::min(id,n);
                }
            }
        }
        struct Bounds {V lo{1e6f},hi{-1e6f};unsigned kind{};};
        std::map<unsigned,Bounds> boxes;
        for(const auto& [p,id]:welded) {
            auto& b=boxes[root(id)];
            const auto v=V(p[0],p[1],p[2])*.0001f;
            b.lo=glm::min(b.lo,v);b.hi=glm::max(b.hi,v);b.kind=unsigned(p[3]);
        }
        for(const auto& [id,b]:boxes) {
            const auto size=b.hi-b.lo;
            const float span=std::max({size.x,size.y,size.z});
            if(span<.022f)continue;
            const float range=b.kind==8?4.62f:b.kind==47?3.34f:
                              (b.kind==38||b.kind==62)?std::min(5.2f,1.46f+2.54f*span):1.46f+1.57f*span;
            lamps.push_back({.5f*(b.hi+b.lo),.5f*size,range,b.kind});
        }
    }
    template<class F> void visit(F&& emit) const {
        for(const auto& lamp:lamps) {
            const auto cell=[](V p) {
                return glm::clamp(glm::ivec3(glm::floor((p-origin)*scale)),glm::ivec3(0),dimensions-1);
            };
            const auto radius=lamp.extent*.65f+lamp.reach;
            auto low=lamp.center-radius;
            auto high=lamp.center+radius;
            // The hood reaches zero 26 cm above the tube. Test the
            // complete cell, including the boundaries of both decks.
            if(lamp.kind==8 || (lamp.kind==7 && std::max(lamp.extent.x,lamp.extent.z)>=.51f))
                high.y=std::min(high.y,lamp.center.y+.261f);
            // The wall panels face into the sluice. The steel backing
            // and slab block their return into the work bays and roof.
            if(lamp.kind==62) {
                if(lamp.center.x<7.52f)low.x=lamp.center.x-.29f;
                else high.x=lamp.center.x+.29f;
                high.y=std::min(high.y,3.10f);
            }
            const auto lo=cell(low),hi=cell(high);
            for(int y=lo.y;y<=hi.y;++y)for(int z=lo.z;z<=hi.z;++z)for(int x=lo.x;x<=hi.x;++x) {
                const auto center=origin+(V(x,y,z)+.5f)/scale;
                // Evaluate the same monotone, rounded emitter distance
                // as lamps() at the closest possible position in the cell.
                const auto d=glm::max(glm::abs(center-lamp.center)-.5f/scale,V(0));
                const auto gap=d-glm::min(d,lamp.extent)*.65f;
                if(glm::dot(gap,gap)<=lamp.reach*lamp.reach+.0001f)emit(address(x,y,z),lamp);
            }
        }
    }
    void index() {
        constexpr auto count=dimensions.x*dimensions.y*dimensions.z;
        std::vector<unsigned> heads(count);
        visit([&](unsigned i,const Lamp&){heads[i]+=2;});
        unsigned end=count;
        for(auto& head:heads) {end+=head;head=end;}
        if(end>(1u<<23))throw std::runtime_error("Too many overlapping station lights");
        data.resize((end+width-1)/width*width,Entry(0));
        visit([&](unsigned i,const Lamp& l){
            unsigned at=heads[i]-=2;
            data[at]=Entry(l.center,l.reach);
            data[at+1]=Entry(l.extent,float(l.kind));
            data[i].x=float(at);data[i].y+=1;
        });
    }
};
} // namespace undertow
