#include "visibility.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <unordered_map>
#include <stdexcept>

namespace undertow {
using glm::vec3;
namespace {
// Matches the station branches of bend() in scene.hlsl.
bool vegetation(std::uint32_t material) {
    return material==32 || material==44 || material==45;
}
// Retain a real vertex (including UVs, normals, material and skin) per
// cell. A scene uses one common grid across all visibility batches so the
// same edge on two adjacent pieces cannot collapse in different directions.
Draw reducedMesh(const Scene& scene,Draw src,std::vector<std::uint32_t>& packed,float cell,
                 std::span<Visibility::Caster> station={}) {
    if(!src.count)return {};
    struct Pick {std::uint32_t index;float score;};
    std::unordered_map<std::uint64_t,Pick> groups;
    groups.reserve(src.count/20);
    const auto key=[&](std::uint32_t index){
        const auto& v=scene.vertices[index];
        const auto& p=v.position;
        const auto pos=glm::vec3(p.x,p.y,p.z)/cell;
        const auto center=glm::round(pos);
        const auto axis=[](float f){return std::uint64_t(std::uint16_t(int(f)));};
        return std::pair{(std::uint64_t(v.material)<<48)|(axis(center.x)<<32)|
                        (axis(center.y)<<16)|axis(center.z),glm::dot(pos-center,pos-center)};
    };
    // Pointers into the map survive a rehash. Keep a compact direct lookup
    // for this mesh, rather than a new entry per vertex of the whole island.
    const auto begin=packed.begin()+src.first;
    const auto [least,greatest]=std::minmax_element(begin,begin+src.count);
    const auto first=*least;
    std::vector<const Pick*> selected(*greatest-first+1);
    for(std::uint32_t i=src.first;i<src.first+src.count;++i) {
        const auto index=packed[i];
        if(selected[index-first])continue;
        if(!station.empty()) {
            // The height field defines collision. Its relief, cutout leaves
            // and the moving water and wind geometry remain untouched.
            const auto material=scene.vertices[index].material;
            if(material>=64 || vegetation(material))continue;
        }
        const auto [code,d]=key(index);
        auto [it,inserted]=groups.try_emplace(code,Pick{index,d});
        if(!inserted && d<it->second.score)it->second={index,d};
        selected[index-first]=&it->second;
    }
    const auto vertex=[&](std::uint32_t i) {
        const auto index=packed[i];
        const auto* pick=selected[index-first];
        return pick?pick->index:index;
    };
    auto append=[&](Draw original) {
        Draw result{std::uint32_t(packed.size()),0};
        for(std::uint32_t i=original.first;i<original.first+original.count;i+=3) {
            const auto a=vertex(i),b=vertex(i+1),c=vertex(i+2);
            if(a!=b&&b!=c&&c!=a) {
                packed.push_back(a);packed.push_back(b);packed.push_back(c);
            }
        }
        result.count=std::uint32_t(packed.size())-result.first;
        if(result.count==original.count && station.empty()) {
            packed.resize(result.first);
            return original;
        }
        return !result.count&&station.empty()?original:result;
    };
    if(station.empty())return append(src);
    for(auto& batch:station) {
        const auto material=scene.vertices[packed[batch.draw.first]].material;
        if(!batch.moves && material<64)batch.distant=append(batch.draw);
        else batch.distant=batch.draw;
    }
    return {};
}
}
TideRows tideRows(const glm::mat4& inverse,vec3 eye,const World& world,float water) {
    // An affine ray on the near rectangle. The sign of vertical travel
    // classifies each half space without dividing at the horizon.
    auto ray=[&](float x,float t) {
        auto q=inverse*glm::vec4(x,2*t-1,.5f,1.f);
        return vec3(q)-eye*q.w;
    };
    // Match the maximum vertical deflection in waterPS, with rounding room.
    constexpr float shift=.222f;
    TideRows rows{};
    const float crest=world.land?.91f:.38f;
    if(eye.y>std::max(water+crest,.03f)) {
        // A tilted horizon still uses the higher of its two endpoints.
        float first=1.f;
        for(float x:{-1.f,1.f}) {
            float a=ray(x,0).y,b=ray(x,1).y;
            if(a<=0)first=0;
            else if(b<0)first=std::min(first,a/(a-b));
        }
        if(first>=1.f)return {0,0};
        rows.top=std::max(0.f,first-shift);
    }
    // The solid supporting the beacon can hide the lower mirror entirely.
    // Its projection is convex. Both ends of a row and the bottom corners
    // must be inside before dropping anything between them.
    const auto m=world.beacon;
    if(eye.y<=m.y+.08f || water+crest>=m.y)return rows;
    for(const auto& slab:world.solids) {
        if(slab.shape!=Shape::Solid || std::abs(slab.hi.y-m.y)>.001f ||
           m.x<slab.lo.x||m.x>slab.hi.x||m.z<slab.lo.z||m.z>slab.hi.z)continue;
        auto blocked=[&](float y) {
            for(float x:{-1.f,1.f}) {
                const auto d=ray(x,y);
                if(d.y>=-.00001f)return false;
                const auto hit=eye+d*((slab.hi.y-eye.y)/d.y);
                if(hit.x<=slab.lo.x+.03f || hit.x>=slab.hi.x-.03f ||
                   hit.z<=slab.lo.z+.03f || hit.z>=slab.hi.z-.03f)return false;
            }
            return true;
        };
        if(!blocked(1))continue;
        if(blocked(0))return {0,0};
        float lo=0.f,hi=1.f;
        for(int j=0;j<11;++j) {
            const float mid=.5f*(lo+hi);
            if(blocked(mid))hi=mid;
            else lo=mid;
        }
        rows.bottom=std::min(1.f,hi+shift);
        break;
    }
    return rows;
}
Frustum::Frustum(const glm::mat4& vp,TideRows rows) {
    // Vulkan homogeneous clip space is -w..w for X and Y, 0..w for Z.
    const auto m=glm::transpose(vp);
    planes={m[3]+m[0],m[3]-m[0],(1.f-2*rows.top)*m[3]+m[1],
            (2*rows.bottom-1.f)*m[3]-m[1],m[2],m[3]-m[2]};
}
bool Frustum::sees(vec3 p,vec3 e) const {
    for(const auto& plane:planes) {
        const glm::vec3 n(plane);
        if(glm::dot(n,p)+plane.w+glm::dot(glm::abs(n),e)<-.0001f)return false;
    }
    return true;
}

// A triangle can span a joint, so testing only its strongest influence is
// unsafe. Enclose each weighted endpoint, then conservatively test the union
// of all contributing boxes against each plane after skinning.
void BodyRanges::partition(const Scene& scene, std::span<const std::uint32_t> packed, Draw draw) {
    constexpr std::uint32_t step=3*224;
    ranges.clear();bounds.clear();
    const auto end=draw.first+draw.count;
    for(auto first=draw.first;first<end;first+=step) {
        const auto last=std::min(first+step,end);
        std::array<vec3,jointCount> low{},high{};
        low.fill(vec3(1e9f));
        high.fill(vec3(-1e9f));
        for(auto i=first;i<last;++i) {
            const auto& vertex=scene.vertices[packed[i]];
            const auto& p=vertex.position;
            const vec3 point(p.x,p.y,p.z);
            // fingers() bends in bind space before every weighted bone.
            // Mantle's knuckles are oblique. Flexion moves the tips by
            // up to 67 mm in Y, 65 mm in X and 60 mm in Z.
            const auto primary=vertex.joints&255;
            const bool finger=(primary==8||primary==12)&&p.y<.795f;
            const bool frill=(vertex.material==30||vertex.material==56)&&p.y>1.19f;
            const vec3 travel=finger?vec3(.075f):frill?vec3(.072f):vec3(0);
            auto lo=point-travel,hi=point+travel;
            if(const auto index=gripIndex(vertex)) {
                // Each segment of the grasp lies between two bind-space endpoints.
                const auto& grip=scene.grips.at(index-1);
                for(const auto q:{grip.fold.position,grip.grasp.position}) {
                    lo=glm::min(lo,vec3(q.x,q.y,q.z));
                    hi=glm::max(hi,vec3(q.x,q.y,q.z));
                }
            }
            for(unsigned shift=0;shift<32;shift+=8) {
                if(!((vertex.weights>>shift)&255))continue;
                const auto k=(vertex.joints>>shift)&255;
                if(k>=jointCount)throw std::runtime_error("Invalid joint in body mesh");
                low[k]=glm::min(low[k],lo);
                high[k]=glm::max(high[k],hi);
            }
        }
        const auto begin=std::uint32_t(bounds.size());
        for(unsigned i=0;i<jointCount;++i) {
            if(high[i].x<low[i].x)continue;
            bounds.push_back({(low[i]+high[i])*.5f,(high[i]-low[i])*.5f+vec3(.001f),i});
        }
        if(begin==bounds.size())throw std::runtime_error("Unweighted body mesh");
        ranges.push_back({{first,last-first},begin,std::uint32_t(bounds.size())});
    }
}

void BodyRanges::collect(std::vector<Draw>& out,const glm::mat4& clip,
                         std::span<const glm::mat4,jointCount> pose) const {
    out.clear();
    std::array<std::array<glm::vec4,6>,jointCount> planes;
    for(unsigned i=0;i<jointCount;++i)planes[i]=Frustum(clip*pose[i]).planes;
    for(const auto& r:ranges) {
        unsigned outside=63;
        for(auto k=r.first;k<r.end && outside;++k) {
            const auto& b=bounds[k];
            unsigned rejected=0;
            for(unsigned i=0;i<6;++i) {
                const auto& plane=planes[b.joint][i];
                const vec3 n(plane);
                const float farthest=glm::dot(n,b.center)+plane.w+glm::dot(glm::abs(n),b.extent);
                if(farthest<-.0001f)rejected|=1u<<i;
            }
            outside&=rejected;
        }
        if(outside)continue;
        if(!out.empty() && out.back().first+out.back().count==r.draw.first)
            out.back().count+=r.draw.count;
        else out.push_back(r.draw);
    }
}

std::vector<std::uint32_t> Visibility::partition(const Scene& scene) {
    struct Cell {
        vec3 low{1e9f},high{-1e9f};
        std::vector<std::uint32_t> indices;
    };
    std::map<std::array<int,4>,Cell> cells;
    std::vector<std::uint32_t> packed=scene.indices;
    // Both roles use one draw. Order the shared steelwork first and
    // append the shell and amber seams, even when glTF interleaves them.
    const auto cover=scene.draws[Cover];
    steelCover={cover.first,0};
    auto cursor=cover.first;
    for(bool shell:{false,true}) {
        for(auto k=cover.first;k<cover.first+cover.count;k+=3) {
            const auto code=scene.vertices[scene.indices[k]].material;
            if((code==57 || code==38)!=shell)continue;
            std::copy_n(scene.indices.begin()+k,3,packed.begin()+cursor);
            cursor+=3;
        }
        if(!shell)steelCover.count=cursor-cover.first;
    }
    const auto position=[&](std::size_t i) {
        const auto& p=scene.vertices[scene.indices[i]].position;
        return vec3(p.x,p.y,p.z);
    };
    const auto site=scene.draws[Station];
    // In the primary view these large surfaces occlude the majority
    // of the pier. Keep exactly the original positions and winding.
    // The distant terrain and small fittings cost more to draw twice
    // than they save. Do not include alpha-tested foliage.
    occluders={std::uint32_t(packed.size()),0};
    for(auto k=site.first;k<site.first+site.count;k+=3) {
        const auto a=position(k),b=position(k+1),c=position(k+2);
        const auto p=(a+b+c)/3.f;
        const float range=std::max(std::abs(p.x),std::abs(p.z));
        if(range<26.f) {
            const auto material=scene.vertices[scene.indices[k]].material;
            const auto area=glm::cross(b-a,c-a);
            // Twice the area of a 4 cm square. The depth pass covers
            // railing faces and window frames, but skips the tiny fittings.
            constexpr float twiceArea=.0032f;
            if(!vegetation(material) && glm::dot(area,area)>twiceArea*twiceArea) {
                packed.insert(packed.end(),scene.indices.begin()+k,scene.indices.begin()+k+3);
                occluders.count+=3;
            }
        }
        // Do not enlarge a deck cell to include the trees and entire
        // cliff behind it. Separate slabs also tighten both sun cascades.
        const int scale=range<28?4:range<82?10:34;
        auto& cell=cells[{int(std::floor(p.x/scale)),int(std::floor(p.z/scale)),
                          int(std::floor((p.y+1.5f)/(2*scale))),scale}];
        cell.low=glm::min(cell.low,glm::min(a,glm::min(b,c)));
        cell.high=glm::max(cell.high,glm::max(a,glm::max(b,c)));
        cell.indices.insert(cell.indices.end(),scene.indices.begin()+k,scene.indices.begin()+k+3);
    }
    auto dst=site.first;
    chunks.clear();casters.clear();
    for(const auto& [key,cell]:cells) {
        const auto count=std::uint32_t(cell.indices.size());
        std::copy(cell.indices.begin(),cell.indices.end(),packed.begin()+dst);
        // Include the maximum lateral excursion of the wind shader.
        chunks.push_back({(cell.high+cell.low)*.5f,(cell.high-cell.low)*.5f+vec3(.06f,.01f,.04f),
                          {dst,count}});
        auto& chunk=chunks.back();
        chunk.firstCaster=std::uint32_t(casters.size());
        // A cell can contain the foot of a piling and the whole deck
        // above it. Bound shorter runs so the upper reflection does not
        // process underwater hardware, even if both share a material.
        constexpr unsigned run=288*3;
        for(auto k=dst;k<dst+count;k+=3) {
            const auto material=scene.vertices[packed[k]].material;
            const bool wind=vegetation(material);
            if(k==dst || casters.back().moves!=wind || casters.back().draw.count==run)
                casters.push_back({{k,3},wind});
            else casters.back().draw.count+=3;
        }
        for(auto i=chunk.firstCaster;i<casters.size();++i) {
            auto& span=casters[i];
            vec3 low(1e9f),high(-1e9f);
            for(auto k=span.draw.first;k<span.draw.first+span.draw.count;++k) {
                const auto& p=scene.vertices[packed[k]].position;
                const vec3 point(p.x,p.y,p.z);
                low=glm::min(low,point);high=glm::max(high,point);
            }
            span.center=(low+high)*.5f;
            span.extent=(high-low)*.5f+(span.moves?vec3(.06f,.01f,.04f):vec3(.0001f));
        }
        chunk.pastCaster=std::uint32_t(casters.size());
        dst+=count;
    }
    if(dst!=site.first+site.count)throw std::logic_error("Station index count changed during partition");
    distantProps={};
    if(scene.tributary.count) {
        reducedMesh(scene,site,packed,districtCell,casters);
        for(Asset a:{Camp,Bower,Wood,Fibre,Glass,Ring,BearBody,BearHead,BearJaw,
                     BearFL,BearFR,BearBL,BearBR,HallSteps,Rainbreak,
                     GloamBody,GloamHead,GloamJaw,GloamTail,GloamFL,GloamFR,GloamBL,GloamBR,
                     RatchetBody,RatchetHead,RatchetJaw,RatchetFL,RatchetFR,RatchetBL,RatchetBR})
            distantProps[a]=reducedMesh(scene,scene.draws[a],packed,propCell);
    }
    for(unsigned role=0;role<firstPerson.size();++role) {
        Draw draw{};
        draw.first=std::uint32_t(packed.size());
        const auto actor=scene.draws[hunterBodies[role]];
        if(!actor.count)continue;
        for(auto k=actor.first;k<actor.first+actor.count;k+=3) {
            const auto a=position(k),b=position(k+1),c=position(k+2);
            const auto minY=std::min({a.y,b.y,c.y});
            // The inside seam crosses the old torso-width cutoff at the
            // elbow. Classify complete triangles by the rig instead, before
            // both the depth pass and the fallback colour pass.
            const auto onArm=[&](unsigned n) {
                const auto joint=scene.vertices[scene.indices[n]].joints&255u;
                return (joint>=6&&joint<=8)||(joint>=10&&joint<=12);
            };
            const float shoulder=role%2==1?1.29f:1.395f;
            if(minY>shoulder || (minY>1.f&&!onArm(k)&&!onArm(k+1)&&!onArm(k+2)))continue;
            // The first-person neckline crosses Mantle's lowest shoulder
            // plate. Omit the whole plate and its drops in this view only.
            // The separate forearm plates end below 1.10 m at rest.
            const auto material=scene.vertices[scene.indices[k]].material;
            if(role%2==1 && minY>1.2f && (material==29 || material==55))continue;
            packed.insert(packed.end(),scene.indices.begin()+k,scene.indices.begin()+k+3);
        }
        draw.count=std::uint32_t(packed.size())-draw.first;
        firstPerson[role].partition(scene,packed,draw);
        silhouette[role]=reducedMesh(scene,actor,packed,.018f);
        midDetail[role]=reducedMesh(scene,actor,packed,mediumCell);
        nearDetail[role]=reducedMesh(scene,actor,packed,nearCell);
    }
    return packed;
}

void Visibility::collectSun(std::vector<Draw>& out,const Frustum& clip,bool moving) const {
    out.clear();
    for(const auto& chunk:chunks) {
        if(!clip.sees(chunk.center,chunk.extent))continue;
        for(auto k=chunk.firstCaster;k<chunk.pastCaster;++k) {
            if(casters[k].moves!=moving)continue;
            const auto part=casters[k].draw;
            if(!out.empty() && out.back().first+out.back().count==part.first)out.back().count+=part.count;
            else out.push_back(part);
        }
    }
}

void Visibility::surfaces(Surfaces& lists,std::span<const std::uint32_t> visible,
                          const Frustum& clip,float minimumY,bool distant) const {
    lists.solid.clear();
    lists.leaves.clear();
    for(auto i:visible) {
        const auto& chunk=chunks[i];
        for(auto k=chunk.firstCaster;k<chunk.pastCaster;++k) {
            const auto& span=casters[k];
            if(span.center.y+span.extent.y<minimumY || !clip.sees(span.center,span.extent))continue;
            auto& out=span.moves?lists.leaves:lists.solid;
            const auto part=distant?span.distant:span.draw;
            if(!part.count)continue;
            if(!out.empty() && out.back().first+out.back().count==part.first)
                out.back().count+=part.count;
            else out.push_back(part);
        }
    }
}

void Visibility::collect(std::vector<std::uint32_t>& out,const Frustum& frustum,
                         vec3 eye,float minimumY) const {
    out.clear();
    for(std::uint32_t i=0;i<chunks.size();++i) {
        const auto& b=chunks[i];
        if(b.center.y+b.extent.y>=minimumY&&frustum.sees(b.center,b.extent))out.push_back(i);
    }
    const auto distanceSquared=[&](std::uint32_t i) {
        const auto d=glm::max(glm::abs(eye-chunks[i].center)-chunks[i].extent,vec3(0));
        return glm::dot(d,d);
    };
    std::sort(out.begin(),out.end(),[&](auto a,auto b) {return distanceSquared(a)<distanceSquared(b);});
}
} // namespace undertow
