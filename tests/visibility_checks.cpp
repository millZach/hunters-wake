#include "visibility.hpp"
#include "waterline.hpp"
#include <iostream>
#include <stdexcept>

using namespace undertow;

int main() try {
    Scene s;
    const auto add=[&](unsigned joint,unsigned weights) {
        const auto base=std::uint32_t(s.vertices.size());
        for(Vec3 p : {Vec3{0,0,.5f},Vec3{.2f,0,.5f},Vec3{0,.2f,.5f}})
            s.vertices.push_back({p,{},0,0,joint,weights});
        return base;
    };
    const auto left=add(0,255),right=add(1,255),middle=add(1<<8,127|(128<<8));
    // Each endpoint of the blend is outside the frustum, on opposite
    // sides. Their weighted midpoint must survive. Preserve a nonzero offset.
    s.indices={left,left,left};
    constexpr unsigned count=224*3;
    for(auto id : {left,middle,middle,right,middle})
        for(unsigned i=0;i<count;++i)s.indices.push_back(id+i%3);
    BodyRanges body;
    body.partition(s,s.indices,{3,5*count});
    std::vector<Draw> draws;
    std::array<glm::mat4,jointCount> bones;
    bones.fill(glm::mat4(1));
    auto check=[&](std::initializer_list<Draw> expected) {
        body.collect(draws,glm::mat4(1),bones);
        if(draws.size()!=expected.size())throw std::runtime_error("Unexpected range count");
        unsigned i=0;
        for(const auto& part:expected) {
            const auto actual=draws[i++];
            if(actual.first!=part.first||actual.count!=part.count)
                throw std::runtime_error("Visible indices changed order or were lost");
        }
    };
    check({{3,5*count}});
    bones[0][3].x=-3;
    bones[1][3].x=3;
    check({{3+count,2*count},{3+4*count,count}});
    bones[1][3].x=-2;
    check({});
    bones[0][3].x=bones[1][3].x=0;
    bones[1][3].z=bones[0][3].z=-1;
    check({});
    bones[1][3].z=0;
    check({{3+count,4*count}});
    // Bind-pose fingertips beyond the right edge can still curl into
    // view. A completely off-screen hand should still be rejected.
    Scene digits;
    for(Vec3 p:{Vec3{.361f,.38f,.5f},Vec3{.376f,.40f,.5f},Vec3{.38f,.36f,.5f}})
        digits.vertices.push_back({p,{},0,30,12,255});
    digits.indices={0,1,2};
    body.partition(digits,digits.indices,{0,3});
    bones[12][3].x=.714f;
    check({{0,3}});
    bones[12][3].x=.86f;
    check({});
    // Opaque and wind-driven triangles share a cell. The two shadow
    // passes must partition it without changing the normal colour order.
    Scene site;
    for(unsigned code : {4,32,44,1,45,49,49,32}) {
        const auto first=std::uint32_t(site.vertices.size());
        const float z=first>=18?-8.f:.6f;
        for(Vec3 p : {Vec3{0,0,z},Vec3{.2f,0,z},Vec3{0,.2f,z}}) {
            site.indices.push_back(std::uint32_t(site.vertices.size()));
            site.vertices.push_back({p,{},0,code});
        }
    }
    site.draws[Station]={0,std::uint32_t(site.indices.size())};
    Visibility vis;
    const auto ids=vis.partition(site);
    const Frustum camera(glm::mat4(1));
    for(bool moving : {true,false}) {
        vis.collectSun(draws,camera,moving);
        std::vector<unsigned> actual;
        for(auto d:draws)for(auto i=d.first;i<d.first+d.count;i+=3) {
            const auto id=ids.at(i);
            if(ids.at(i+1)!=id+1 || ids.at(i+2)!=id+2)
                throw std::runtime_error("A caster lost its winding");
            actual.push_back(site.vertices.at(id).material);
        }
        const auto expected=moving?std::vector<unsigned>{32,44,45}:std::vector<unsigned>{4,1,49};
        if(actual!=expected)throw std::runtime_error("Missing, repeated or misclassified shadow triangle");
    }
    // A post crosses all tide levels, a hanging section only the two
    // highest. Neither the floor nor an unplaced asset can emit foam.
    Scene coast;
    auto panel=[&](float x,float bottom,float lo,float hi) {
        const auto start=std::uint32_t(coast.vertices.size());
        for(auto p : {Vec3{x,bottom,lo},Vec3{x,1,lo},Vec3{x,1,hi},Vec3{x,bottom,hi}})
            coast.vertices.push_back({p});
        for(auto id : {0,1,2,3,0,2})coast.indices.push_back(start+id);
    };
    panel(1,-1,-100,100);
    panel(-2,.25f,-1,1);
    panel(45,-2,-1,1);
    for(auto p:{Vec3{-12,0,-12},Vec3{12,0,-12},Vec3{6,0,10}}) {
        coast.indices.push_back(std::uint32_t(coast.vertices.size()));
        coast.vertices.push_back({p});
    }
    coast.draws[Station]={0,std::uint32_t(coast.indices.size())};
    panel(12,-1,-1,1);
    Waterline shore(coast);
    auto distance=[&](int x,int z,int layer) {
        const int center=Waterline::side/2;
        return shore.pixels.at((z+center)*Waterline::side+x+center)[layer];
    };
    for(int k=0;k<4;++k) {
        if(distance(16,0,k)!=0||distance(18,0,k)!=20||distance(12,2,k)!=40||
            distance(-32,0,k)!=(k<2?255:0)||distance(192,0,k)!=255||distance(507,0,k)!=255)
            throw std::runtime_error("Unexpected high or low tide contact");
    }
    std::cout<<"Body visibility, draw order, sun casters and water contacts passed\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
