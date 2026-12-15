#include "undertow/content.hpp"
#include "undertow/foliage.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <type_traits>

namespace undertow {
namespace {
using Bytes = std::vector<std::byte>;
namespace fs = std::filesystem;
constexpr std::uint32_t worldId=0x33575455, sceneId=0x454d5455; // UTW3 / UTME
constexpr std::uint32_t maxVertices=7500000,maxIndices=26500000;
static_assert(std::endian::native==std::endian::little && sizeof(Collider)==32);
struct Header { std::uint32_t magic, size; std::uint64_t otherHash; };
static_assert(sizeof(Header)==16);
void require(bool ok, const char* msg) {
    if (!ok) throw std::runtime_error(msg);
}
template<class T> void append(Bytes& b,const T& t) {
    static_assert(std::is_trivially_copyable_v<T>);
    auto ptr=reinterpret_cast<const std::byte*>(&t);
    b.insert(b.end(),ptr,ptr+sizeof(T));
}
template<class T> void appendList(Bytes& b,const std::vector<T>& v) {
    static_assert(std::is_trivially_copyable_v<T>);
    append(b,static_cast<std::uint32_t>(v.size()));
    const auto bytes=std::as_bytes(std::span(v));
    b.insert(b.end(),bytes.begin(),bytes.end());
}
struct Reader {
    std::span<const std::byte> data;
    void read(void* dst, std::size_t n) {
        require(n<=data.size(),"Truncated map payload");
        std::memcpy(dst,data.data(),n);
        data=data.subspan(n);
    }
    template<class T> T take() { T t; read(&t,sizeof t);return t; }
    template<class T> void list(std::vector<T>& v,std::size_t limit,bool allowEmpty=false) {
        auto n=take<std::uint32_t>();
        require((n>0 || allowEmpty) && n<=limit && n<=data.size()/sizeof(T),"Invalid map array length");
        v.resize(n);
        if(n)read(v.data(),n*sizeof(T));
    }
};
std::uint64_t hash(std::span<const std::byte> bytes) {
    std::uint64_t result=14695981039346656037ull;
    for (const auto b:bytes) {result^=std::to_integer<unsigned char>(b);result*=1099511628211ull;}
    return result;
}
std::uint64_t combined(std::uint64_t world,std::uint64_t scene) {
    return (world^std::rotl(scene,27))*0x9e3779b185ebca87ull;
}
fs::path meshPath(fs::path p) {return p.replace_extension(".utm");}
void save(const fs::path& name,std::uint32_t id,const Bytes& bytes,std::uint64_t other,
          std::uint64_t fingerprint) {
    std::ofstream out(name,std::ios::binary|std::ios::trunc);
    if (!out) throw std::runtime_error("Cannot write "+name.string());
    Header h{id,static_cast<std::uint32_t>(bytes.size()),other};
    out.write(reinterpret_cast<const char*>(&h),sizeof h);
    out.write(reinterpret_cast<const char*>(&fingerprint),sizeof fingerprint);
    out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
    out.close();
    require(bool(out),"Cannot finish cooked content");
}
Bytes load(const fs::path& name,std::uint32_t magic,std::uint64_t& id) {
    std::ifstream f(name,std::ios::binary|std::ios::ate);
    if (!f) throw std::runtime_error("Cannot open "+name.string());
    auto end=f.tellg();
    f.seekg(0);
    Header h{};
    f.read(reinterpret_cast<char*>(&h),sizeof h);
    f.read(reinterpret_cast<char*>(&id),sizeof id);
    require(f && h.magic==magic && h.size<=(magic==worldId?1048576u:420u*1024*1024) &&
        end==std::streamoff(h.size+sizeof h+sizeof id),"Unrecognized or incomplete cooked content");
    Bytes b(h.size);
    f.read(reinterpret_cast<char*>(b.data()),b.size());
    const auto got=magic==worldId ? combined(hash(b),h.otherHash):combined(h.otherHash,hash(b));
    require(f && got==id,"Content checksum failed. Rebuild Tide Station.");
    return b;
}
void validate(const World& w) {
    auto valid=[](Vec3 v){return std::abs(v.x)<10000 && std::abs(v.y)<10000 && std::abs(v.z)<10000;};
    require(!w.roofs.empty()&&w.roofs.size()<=65536,"Missing or excessive overhead geometry");
    for(const auto& face:w.roofs)for(auto p:face)
        require(valid(p)&&p.y>=3.85f,"Invalid overhead geometry");
    require(!w.solids.empty() && w.solids.size()<=4096,"Missing or excessive collision geometry");
    require(w.spawns[0].feet.z>w.divideZ && w.spawns[1].feet.z<w.divideZ,
            "The two spawns must lie on opposite sides of the preparation line");
    for (auto& c:w.solids) {
        require(valid(c.lo) && valid(c.hi) && c.hi.x>c.lo.x && c.hi.y>c.lo.y && c.hi.z>c.lo.z,
                "Degenerate collision box");
        require(((c.shape==Shape::Solid || c.shape==Shape::OpenRail) && c.climb==0) ||
                (c.shape==Shape::Ramp && c.climb!=0 && c.climb>=-2 && c.climb<=2),"Invalid slope");
    }
    auto checkFloor=[&](Vec3 p) {
        require(valid(p),"Bad level marker");
        bool supported=false;
        for (auto& c:w.solids) {
            if (p.x<c.lo.x || p.x>c.hi.x || p.z<c.lo.z || p.z>c.hi.z) continue;
            if (std::abs(c.hi.y-p.y)<.02f) supported=true;
            require(c.hi.y<=p.y+.02f || c.lo.y>=p.y+1.8f,"Level marker obstructed");
        }
        require(supported,"Level marker needs a floor collider");
    };
    for (auto& s:w.spawns) {require(std::isfinite(s.yaw),"Invalid heading");checkFloor(s.feet);}
    for (auto p:w.pickups) checkFloor(p);
    checkFloor(w.beacon);
}
void validate(const Scene& s) {
    require(!s.vertices.empty() && s.vertices.size()<=maxVertices && s.indices.size()<=maxIndices,
            "Invalid geometry budget");
    std::size_t end=0;
    for (auto d:s.draws) {
        require(d.first==end && d.count>0 && d.count%3==0,"Missing or invalid mesh section");
        end+=d.count;
    }
    require(s.stationCore<=s.draws[Station].count && s.stationCore%3==0,"Invalid station extent");
    require(end==s.indices.size(),"Invalid geometry ranges");
    for (auto i:s.indices) require(i<s.vertices.size(),"Mesh index out of range");
    for (const auto& body:s.bind) for(auto joint:body)
        require(std::abs(joint.x)<3 && std::abs(joint.y)<3 && std::abs(joint.z)<3,"Invalid joint pivot");
    auto finite=[](Vec3 p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);};
    auto unit=[](Vec3 n){return std::abs(n.x*n.x+n.y*n.y+n.z*n.z-1.f)<.001f;};
    std::size_t keyed=0;
    for (auto& v:s.vertices) {
        for(unsigned shift=0;shift<32;shift+=8)
            require(((v.joints>>shift)&255)<jointCount,"Skin index outside rig");
        require(finite(v.position)&&finite(v.normal)&&v.material<64,"Invalid mesh attribute");
        // The cooker emits one record per keyed vertex, in vertex order.
        if(const auto index=gripIndex(v)) {
            ++keyed;
            require(index==keyed && index<=s.grips.size() && v.weights && unit(v.normal),"Invalid grip vertex");
            const auto& g=s.grips[index-1];
            for(const auto& pose:{g.fold,g.grasp})
                require(finite(pose.position) && unit(pose.normal),"Invalid grip attribute");
        }
    }
    require(keyed==s.grips.size(),"Unreferenced grip data");
}
} // namespace

std::uint64_t writeContent(const std::filesystem::path& p, const World& w, const Scene& s) {
    validate(w);validate(s);
    Bytes b,m;
    append(b,w.divideZ);append(b,w.spawns);append(b,w.pickups);append(b,w.beacon);appendList(b,w.solids);
    require(w.leafArea.size()==foliage::bytes,"Missing foliage volumes");
    appendList(b,w.leafArea);
    appendList(b,w.roofs);
    append(m,s.draws);append(m,s.bind);append(m,s.stationCore);appendList(m,s.vertices);appendList(m,s.indices);
    appendList(m,s.grips);
    const auto wh=hash(b),mh=hash(m),id=combined(wh,mh);
    if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path());
    save(meshPath(p),sceneId,m,wh,id);
    save(p,worldId,b,mh,id);
    return id;
}
World readWorld(const std::filesystem::path& p) {
    World w;auto bytes=load(p,worldId,w.fingerprint);Reader r{bytes};
    w.divideZ=r.take<float>();w.spawns=r.take<decltype(w.spawns)>();w.pickups=r.take<decltype(w.pickups)>();
    w.beacon=r.take<Vec3>();
    r.list(w.solids,4096);
    // Station replays depend only on the original station portion. The
    // island folds the vegetation and roofs into its gameplay identifier.
    w.mapId=hash(std::span<const std::byte>(bytes).first(bytes.size()-r.data.size()));
    r.list(w.leafArea,foliage::bytes);
    require(w.leafArea.size()==foliage::bytes,"Invalid foliage volumes");
    r.list(w.roofs,65536);
    require(r.data.empty(),"Unexpected world data");
    validate(w);return w;
}
Scene readScene(const std::filesystem::path& p,std::uint64_t fingerprint) {
    std::uint64_t id{};auto bytes=load(meshPath(p),sceneId,id);
    require(fingerprint==id,"World and visible geometry are from different builds");
    Reader r{bytes}; Scene s;s.draws=r.take<decltype(s.draws)>();s.bind=r.take<decltype(s.bind)>();s.stationCore=r.take<std::uint32_t>();
    r.list(s.vertices,maxVertices);r.list(s.indices,maxIndices);
    r.list(s.grips,s.vertices.size(),true);
    require(r.data.empty(),"Unexpected bytes in scene");validate(s);return s;
}
} // namespace undertow
