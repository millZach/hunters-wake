#pragma once
#include "undertow/world.hpp"
#include "undertow/field_state.hpp"
#include <algorithm>

namespace undertow {
// Wilds uses metres and the same triangle diagonal in the motor, the sight
// trace, the agent and the renderer. Coordinates match the station survey.
enum class Growth : std::uint8_t { Fir, Cedar, Pine, Snag, Boulder, Fern, Brush, Grass, Log };
struct Plant {
    Vec3 base{};
    float yaw{},scale{};
    Growth kind{};
};
enum class Material : std::uint8_t { Wood, Fibre, Glass };
struct CacheSite { Vec3 feet{}; Material type{}; unsigned amount{}; };
inline constexpr unsigned cacheCount=112;
inline constexpr float splitZone=45.f;
inline constexpr float shallows=-.82f;
struct Island {
    static constexpr int length=800,width=600,spacing=2;
    static constexpr int nx=width/spacing+1,nz=length/spacing+1;
    static constexpr int chunk=10,cx=width/chunk,cz=length/chunk;
    static constexpr float minX=-width/2.f,minZ=-length/2.f;
    std::vector<float> ground;
    std::vector<std::uint8_t> steep;
    struct Creek {float z,level,half;};
    static Creek runoff(float x);
    static float waterAt(Vec3 p,float tide);
    bool cliff(float x,float z) const;
    std::vector<Plant> plants;
    std::vector<Collider> trunks;
    std::array<CacheSite,cacheCount> caches{};
    std::array<Vec3,2> camps{};
    std::array<Vec3,herdSize> dens{};
    struct Cell {
        std::vector<unsigned> solids,plants,roofs;
        float low{1e3f},high{-1e3f};
    };
    std::vector<Cell> grid;
    float dryArea{},usableArea{};
    static constexpr Vec3 pool{-50.38f,3.60f,6.6f};
    float soil(float x,float z) const;
    float elevation(float x,float z) const;
    bool clearGround(Vec3 a,Vec3 b) const;
    bool open(Vec3 p,float margin=.39f) const;
    float canopy(Vec3 at) const;
    static int col(float x){return std::clamp(int((x-minX)/chunk),0,cx-1);}
    static int row(float z){return std::clamp(int((z-minZ)/chunk),0,cz-1);}
    const Cell& cell(float x,float z) const {return grid[row(z)*cx+col(x)];}
    template<class Fn> void nearby(Vec3 p,float x,float z,Fn fn) const {
        const int left=col(p.x-x),right=col(p.x+x),top=row(p.z-z),bottom=row(p.z+z);
        for(int j=top;j<=bottom;++j)for(int i=left;i<=right;++i)fn(grid[j*cx+i]);
    }
    template<class Fn> void obstacles(Vec3 p,float radius,Fn fn) const {
        nearby(p,radius,radius,[&](const Cell& c){for(const auto i:c.solids)fn(trunks[i]);});
    }
};
// The island is attached once before players enter. No runtime geometry
// or navigation is accepted from peers.
void expandIsland(World&);
inline std::uint64_t networkId(const World& w) {return w.land?w.fingerprint^w.mapId:w.fingerprint;}
} // namespace undertow
