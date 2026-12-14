#include "visibility.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <unordered_map>
#include <stdexcept>

namespace undertow {
using glm::vec3;
namespace {
// Use real rigged vertices for lower resolution passes. The representative
// closest to each cell centre keeps its UVs, skin weights and material.
// The full-resolution camera always draws the original mesh.
Draw reducedHunter(const Scene& scene,Draw src,std::vector<std::uint32_t>& packed,float cell) {
    struct Pick {std::uint32_t index;float score;};
    std::unordered_map<std::uint64_t,Pick> groups;
    groups.reserve(src.count/20);
    const auto key=[&](std::uint32_t index){
        const auto& v=scene.vertices[index];
        const auto& p=v.position;
        const glm::vec3 pos=glm::vec3(p.x,p.y,p.z)/cell;
        const glm::vec3 center=glm::round(pos);
        const auto axis=[](float f){return std::uint64_t(std::uint16_t(int(f)));};
        return std::pair{(std::uint64_t(v.material)<<48)|(axis(center.x)<<32)|
                        (axis(center.y)<<16)|axis(center.z),glm::dot(pos-center,pos-center)};
    };
    std::vector<std::uint64_t> codes(scene.vertices.size(),UINT64_MAX);
    for(std::uint32_t i=src.first;i<src.first+src.count;++i) {
        const auto index=scene.indices[i];
        if(codes[index]!=UINT64_MAX)continue;
        const auto [code,d]=key(index);
        codes[index]=code;
        auto [it,inserted]=groups.try_emplace(code,Pick{index,d});
        if(!inserted && d<it->second.score)it->second={index,d};
    }
    const auto vertex=[&](std::uint32_t i) {return groups.at(codes[scene.indices[i]]).index;};
    Draw result{std::uint32_t(packed.size()),0};
    for(std::uint32_t i=src.first;i<src.first+src.count;i+=3) {
        const auto a=vertex(i),b=vertex(i+1),c=vertex(i+2);
        if(a!=b&&b!=c&&c!=a) {
            packed.push_back(a);packed.push_back(b);packed.push_back(c);
        }
    }
    result.count=std::uint32_t(packed.size())-result.first;
    return result.count?result:src;
}
}
Frustum::Frustum(const glm::mat4& vp) {
    // Vulkan homogeneous clip space is -w..w for X and Y, 0..w for Z.
    const auto m=glm::transpose(vp);
    planes={m[3]+m[0],m[3]-m[0],m[3]+m[1],m[3]-m[1],m[2],m[3]-m[2]};
}
bool Frustum::sees(vec3 p,vec3 e) const {
    for(const auto& plane:planes) {
        const glm::vec3 n(plane);
        if(glm::dot(n,p)+plane.w+glm::dot(glm::abs(n),e)<-.0001f)return false;
    }
    return true;
}

std::vector<std::uint32_t> Visibility::partition(const Scene& scene) {
    struct Cell {
        vec3 low{1e9f},high{-1e9f};
        std::vector<std::uint32_t> indices;
    };
    std::map<std::array<int,3>,Cell> cells;
    std::vector<std::uint32_t> packed=scene.indices;
    const auto position=[&](std::size_t i) {
        const auto& p=scene.vertices[scene.indices[i]].position;
        return vec3(p.x,p.y,p.z);
    };
    const auto site=scene.draws[Station];
    for(auto k=site.first;k<site.first+site.count;k+=3) {
        const auto a=position(k),b=position(k+1),c=position(k+2);
        const auto p=(a+b+c)/3.f;
        const float range=std::max(std::abs(p.x),std::abs(p.z));
        const int scale=range<28?6:range<82?14:48;
        auto& cell=cells[{int(std::floor(p.x/scale)),int(std::floor(p.z/scale)),scale}];
        cell.low=glm::min(cell.low,glm::min(a,glm::min(b,c)));
        cell.high=glm::max(cell.high,glm::max(a,glm::max(b,c)));
        cell.indices.insert(cell.indices.end(),scene.indices.begin()+k,scene.indices.begin()+k+3);
    }
    auto dst=site.first;
    chunks.clear();
    for(const auto& [key,cell]:cells) {
        const auto count=std::uint32_t(cell.indices.size());
        std::copy(cell.indices.begin(),cell.indices.end(),packed.begin()+dst);
        // Include the maximum lateral excursion of the wind shader.
        chunks.push_back({(cell.high+cell.low)*.5f,(cell.high-cell.low)*.5f+vec3(.06f,.01f,.04f),
                          {dst,count}});
        dst+=count;
    }
    if(dst!=site.first+site.count)throw std::logic_error("Station index count changed during partition");
    for(unsigned role=0;role<firstPerson.size();++role) {
        auto& draw=firstPerson[role];
        draw.first=std::uint32_t(packed.size());
        const auto actor=scene.draws[role?AlienBody:CyborgBody];
        for(auto k=actor.first;k<actor.first+actor.count;k+=3) {
            const auto a=position(k),b=position(k+1),c=position(k+2);
            const auto minY=std::min({a.y,b.y,c.y});
            const auto maxX=std::max({std::abs(a.x),std::abs(b.x),std::abs(c.x)});
            if(minY>1.29f || (minY>1.f && maxX<.21f))continue;
            packed.insert(packed.end(),scene.indices.begin()+k,scene.indices.begin()+k+3);
        }
        draw.count=std::uint32_t(packed.size())-draw.first;
        silhouette[role]=reducedHunter(scene,actor,packed,.018f);
        midDetail[role]=reducedHunter(scene,actor,packed,.007f);
    }
    return packed;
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
