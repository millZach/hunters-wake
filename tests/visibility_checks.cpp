#include "visibility.hpp"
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
    std::cout<<"Body visibility and draw order passed\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
