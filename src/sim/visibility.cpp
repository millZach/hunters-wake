#include <Jolt/Jolt.h>
#include <Jolt/Geometry/RayAABox.h>
#include <Jolt/Geometry/RayTriangle.h>
#include "geometry.hpp"
#include "undertow/foliage.hpp"

namespace undertow {
namespace {
JPH::Vec3 jolt(Vec3 p) { return {p.x,p.y,p.z}; }
}

// Integrate projected leaf area along the viewing segment. Air between
// branches is free. Root transforms mirror growAt() in the main view.
// The front metre fades out in foliagePS to keep the camera unobstructed.
float leafDepth(const World& w,Vec3 from,Vec3 to) {
    if(!w.land||w.leafArea.empty())return 0;
    const float dx=to.x-from.x,dy=to.y-from.y,dz=to.z-from.z;
    const float length=std::sqrt(dx*dx+dy*dy+dz*dz);
    if(length<=2.9f)return 0; // Contact, a reach for supplies or a nearby build site.
    const auto origin=jolt(from);
    const JPH::RayInvDirection ray(jolt(to)-origin);
    float depth=0;
    auto sample=[&](unsigned id,const Plant& plant) {
        const bool tree=plant.kind<=Growth::Pine;
        const bool brush=plant.kind==Growth::Brush;
        if(!tree&&!brush&&plant.kind!=Growth::Fern)return;
        const Vec3 base=plant.base;
        const float scale=plant.scale;
        if(tree&&std::max(from.y,to.y)<base.y+scale*2)return;
        if(!tree&&std::min(from.y,to.y)>base.y+scale*1.55f)return;
        const auto local=origin-jolt(base);
        const float dist=foliage::band(local.Length(),foliage::variation(id));
        if(!tree&&dist>(brush?foliage::brushEnd:foliage::fernEnd))return;
        const auto g=tree?foliage::crown:foliage::shrub;
        const auto sprays=tree?foliage::sprays(dist):foliage::Sprays{};
        const float spread=tree?foliage::spread(id):1.f;
        const float radius=scale*(tree?6.f*std::max(spread,1.f):brush?1.04f:1.38f);
        float enter,leave;
        JPH::RayAABox(local,ray,{-radius,tree?2.f*scale:0.f,-radius},
                      {radius,(tree?26.f:1.58f)*scale,radius},enter,leave);
        enter=std::max(enter,1.f/length);
        leave=std::min(leave,1.f);
        if(enter>=leave)return;
        const float c=sim::math::cos(plant.yaw),s=sim::math::sin(plant.yaw);
        const int asset=tree?3*int(plant.kind)+2:(brush?11:9)+int(!(id&1));
        const auto* field=w.leafArea.data()+foliage::start(asset);
        const float span=(leave-enter)*length/(g.pitch*scale);
        // A full-width crown spans an integral number of steps. Round
        // before adding the end sample so a submillimetre change in ray
        // length can't shift every sample as we pass the same tree.
        const int n=int(span*1.5f+.5f)+1;
        float sum=0;
        for(int i=0;i<n;++i) {
            const float t=enter+(leave-enter)*((i+.5f)/n);
            const float x=(local.GetX()+t*dx)/scale,z=(local.GetZ()+t*dz)/scale;
            const float h=(local.GetY()+t*dy)/scale;
            float k=std::clamp((h-1.5f)/4.9f,0.f,1.f);
            k=k*k*(3-2*k);
            const float inv=1.f/(g.pitch*(1+(spread-1)*k));
            const float u=(c*x-s*z)*inv+g.edge*.5f-.5f;
            const float v=(s*x+c*z)*inv+g.edge*.5f-.5f;
            const float y=(h+.75f*k*(spread-1))/g.pitch-.5f;
            if(u<0||v<0||y<0||u>=g.edge-1||v>=g.edge-1||y>=g.levels-1)continue;
            const int a=int(u),b=int(y),d=int(v);
            const auto* cell=field+g.index(a,b,d);
            auto plane=[&](const std::uint8_t* row) {
                const float lo=row[0]+(u-a)*(row[1]-row[0]);
                const float hi=row[g.edge]+(u-a)*(row[g.edge+1]-row[g.edge]);
                return lo+(v-d)*(hi-lo);
            };
            auto density=[&](const std::uint8_t* p) {
                const float lo=plane(p);
                return lo+(y-b)*(plane(p+g.edge*g.edge)-lo);
            };
            sum+=density(cell);
            if(sprays.side>0)sum+=sprays.side*density(cell-g.size());
            if(sprays.fine>0)sum+=sprays.fine*density(cell-2*g.size());
        }
        depth+=sum*span/(n*foliage::units);
    };
    w.land->nearby({from.x+.5f*dx,0,from.z+.5f*dz},.5f*std::abs(dx)+14.f,
                    .5f*std::abs(dz)+14.f,[&](const Island::Cell& cell) {
        if(depth>3.f||cell.high<std::min(from.y,to.y)||cell.low>std::max(from.y,to.y))return;
        for(auto id:cell.plants)sample(id,w.land->plants[id]);
    });
    return depth;
}

bool lineOfSight(const World& w, const Match& m, Vec3 from, Vec3 to) {
    const auto origin = jolt(from);
    const JPH::RayInvDirection ray(jolt(to)-origin);
    auto blocked = [&](const Collider& box) {
        // Guardrails keep feet on the stairs, but are open to sight and focus.
        if (box.shape == Shape::OpenRail) return false;
        float first, last;
        JPH::RayAABox(origin,ray,jolt(box.lo),jolt(box.hi),first,last);
        if (first > 1 || last < 0) return false;
        if (box.shape == Shape::Solid) return true;
        // The ramp is a clipped box. Height relative to its plane is linear
        // along the segment, so only the two clipped endpoints are needed.
        auto below = [&](float t) {
            Vec3 p{sim::math::lerp(from.x,to.x,t),sim::math::lerp(from.y,to.y,t),sim::math::lerp(from.z,to.z,t)};
            return p.y <= sim::top(box,p);
        };
        return below(std::max(0.f,first)) || below(std::min(1.f,last));
    };
    if(w.land) {
        if(!w.land->clearGround(from,to))return false;
        // Visit short sections of a long diagonal instead of searching
        // every tree inside the bounding rectangle of the whole trace.
        const float dx=to.x-from.x,dz=to.z-from.z;
        const int n=1+int(std::max(std::abs(dx),std::abs(dz))/Island::chunk);
        for(int i=0;i<n;++i) {
            const float t=(i+.5f)/n;
            bool hit=false;
            w.land->nearby({from.x+t*dx,0,from.z+t*dz},std::abs(dx)*.5f/n+.001f,
                           std::abs(dz)*.5f/n+.001f,[&](const Island::Cell& c) {
                if(hit)return;
                for(auto id:c.solids)if(blocked(w.land->trunks[id])){hit=true;return;}
                if(std::max(from.y,to.y)<3.85f||c.roofs.empty())return;
                const auto direction=jolt(to)-origin;
                for(auto id:c.roofs) {
                    const auto& q=w.roofs[id];
                    if(JPH::RayTriangle(origin,direction,jolt(q[0]),jolt(q[1]),jolt(q[2]))<=1.f) {
                        hit=true;return;
                    }
                }
            });
            if(hit)return false;
        }
    }
    for (const auto& b : w.solids) if (blocked(b)) return false;
    for (const auto& p : m.players) if (p.deployed && blocked(sim::cover(p.shelter))) return false;
    if(m.wild)for(const auto& row:m.field.walls)for(const auto& wall:row)
        if(wall.active&&blocked(sim::cover(wall.at)))return false;
    return !w.land||leafDepth(w,from,to)<.82f;
}
} // namespace undertow
