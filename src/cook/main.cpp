#include "undertow/content.hpp"
#include "foliage.hpp"

#define CGLTF_IMPLEMENTATION
#include <cgltf.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <limits>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string_view>

using namespace undertow;
namespace fs = std::filesystem;
namespace {
struct Matrix {
    float m[16];
    explicit Matrix(const cgltf_node* node) {cgltf_node_transform_world(node,m);}
    Vec3 point(Vec3 v = {}) const {
        return {m[0]*v.x+m[4]*v.y+m[8]*v.z+m[12],
                m[1]*v.x+m[5]*v.y+m[9]*v.z+m[13],
                m[2]*v.x+m[6]*v.y+m[10]*v.z+m[14]};
    }
    Vec3 normal(Vec3 n) const {
        auto cross=[](Vec3 a,Vec3 b){return Vec3{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};};
        Vec3 a{m[0],m[1],m[2]}, b{m[4],m[5],m[6]}, c{m[8],m[9],m[10]};
        const auto x=cross(b,c),y=cross(c,a),z=cross(a,b);
        Vec3 p{x.x*n.x+y.x*n.y+z.x*n.z,x.y*n.x+y.y*n.y+z.y*n.z,x.z*n.x+y.z*n.y+z.z*n.z};
        float len=std::sqrt(p.x*p.x+p.y*p.y+p.z*p.z);
        if (!std::isfinite(len) || len<.000001f) throw std::runtime_error("Degenerate normal in mesh");
        return {p.x/len,p.y/len,p.z/len};
    }
};
Vec3 fetch(const cgltf_accessor* a,std::size_t i) {
    float v[3]{};
    if (!a || a->type!=cgltf_type_vec3 || !cgltf_accessor_read_float(a,i,v,3))
        throw std::runtime_error("Expected a three-component glTF vertex attribute");
    return {v[0],v[1],v[2]};
}
struct ShapeKey {
    std::vector<float> positions,normals;
    void read(const cgltf_morph_target& key,std::size_t count) {
        for(const auto& attr:std::span(key.attributes,key.attributes_count)) {
            if(attr.type!=cgltf_attribute_type_position && attr.type!=cgltf_attribute_type_normal)continue;
            auto& values=attr.type==cgltf_attribute_type_position?positions:normals;
            const auto* a=attr.data;
            if(!values.empty() || attr.index!=0 || !a || a->count!=count || a->type!=cgltf_type_vec3 ||
               a->component_type!=cgltf_component_type_r_32f || a->normalized ||
               (a->is_sparse && a->stride!=3*sizeof(float)))
                throw std::runtime_error("Invalid glove shape attribute");
            // Blender can omit zero deltas using sparse glTF accessors.
            values.resize(3*count);
            if(cgltf_accessor_unpack_floats(a,values.data(),values.size())!=values.size())
                throw std::runtime_error("Unreadable glove shape attribute");
        }
        if(positions.empty() || normals.empty())
            throw std::runtime_error("Glove shapes need positions and normals");
    }
    GripPose pose(const Matrix& matrix,Vec3 p,Vec3 n,std::size_t i) const {
        // glTF stores deltas in mesh space, before the node transform.
        auto add=[i](Vec3 v,const auto& d){return Vec3{v.x+d[3*i],v.y+d[3*i+1],v.z+d[3*i+2]};};
        return {matrix.point(add(p,positions)),0,matrix.normal(add(n,normals)),0};
    }
};
void collectCollision(World& w,const cgltf_node& node,std::string_view name) {
    if (!node.mesh) throw std::runtime_error("Collider has no mesh");
    const Matrix m(&node);
    Collider c{{1e8f,1e8f,1e8f},{-1e8f,-1e8f,-1e8f}};
    for (std::size_t i=0;i<node.mesh->primitives_count;i++) {
        auto pos=cgltf_find_accessor(&node.mesh->primitives[i],cgltf_attribute_type_position,0);
        if (!pos) throw std::runtime_error("Missing collision positions");
        for(std::size_t j=0;j<pos->count;j++) {
            auto v=m.point(fetch(pos,j));
            c.lo={std::min(c.lo.x,v.x),std::min(c.lo.y,v.y),std::min(c.lo.z,v.z)};
            c.hi={std::max(c.hi.x,v.x),std::max(c.hi.y,v.y),std::max(c.hi.z,v.z)};
        }
    }
    if(name.starts_with("COL_RAMP_")){
        c.shape=Shape::Ramp;
        switch(name.at(9)) {
            case 'N': c.climb=-2;break;
            case 'S': c.climb=2;break;
            case 'E': c.climb=1;break;
            case 'W': c.climb=-1;break;
            default: throw std::runtime_error("Unknown ramp orientation");
        }
    } else if (name.starts_with("COL_BOX_handrail") || name.starts_with("COL_BOX_deck_edge_") ||
               name.starts_with("COL_BOX_end")) {
        c.shape=Shape::OpenRail;
    } else if (!name.starts_with("COL_BOX_")) throw std::runtime_error("Unknown collision shape");
    w.solids.push_back(c);
}
void appendMesh(Scene& target,const cgltf_node& n,int body) {
    const Matrix matrix(&n);
    const std::string_view name=n.name?n.name:"";
    const bool glove=name.starts_with("ALI_glove_") || name.starts_with("SAI_glove_");
    for (std::size_t k=0;k<n.mesh->primitives_count;++k) {
        const auto& prim=n.mesh->primitives[k];
        if (prim.type!=cgltf_primitive_type_triangles || !prim.material || !prim.material->name)
            throw std::runtime_error("Each primitive needs a material and triangles");
        auto pos=cgltf_find_accessor(&prim,cgltf_attribute_type_position,0);
        auto norm=cgltf_find_accessor(&prim,cgltf_attribute_type_normal,0);
        if (!pos||!norm||pos->count!=norm->count) throw std::runtime_error("Missing vertex attribute");
        unsigned kind=0,rgb=0;
        if (std::sscanf(prim.material->name,"m%2u_%6x",&kind,&rgb)!=2)
            throw std::runtime_error("Material name must start with mNN_RRGGBB");
        const auto joints=cgltf_find_accessor(&prim,cgltf_attribute_type_joints,0);
        const auto weights=cgltf_find_accessor(&prim,cgltf_attribute_type_weights,0);
        const auto uv=cgltf_find_accessor(&prim,cgltf_attribute_type_texcoord,0);
        ShapeKey fold,grasp;
        if(glove) {
            const auto names=n.mesh->target_names;
            if(body!=1 || uv || prim.targets_count!=2 || n.mesh->target_names_count!=2 ||
               !names || !names[0] || !names[1] || std::string_view(names[0])!="Fold" ||
               std::string_view(names[1])!="Grasp")
                throw std::runtime_error("Alien gloves require Fold and Grasp shape keys and no UVs");
            fold.read(prim.targets[0],pos->count);
            grasp.read(prim.targets[1],pos->count);
        }
        if((kind==32 || kind==12 || (kind>=42 && kind<=45)) && !uv)
            throw std::runtime_error("Vegetation and scanned surfaces require texture coordinates");
        const auto colors=cgltf_find_accessor(&prim,cgltf_attribute_type_color,0);
        std::array<std::uint32_t,jointCount> palette{};
        if(body>=0) {
            if(!joints || !weights || !n.skin || n.skin->joints_count!=jointCount)
                throw std::runtime_error("Hunter requires a complete armature and skin weights");
            std::array<bool,jointCount> assigned{};
            for(std::size_t j=0;j<jointCount;++j){
                const auto node=n.skin->joints[j];unsigned id{};
                if(!node || !node->name || std::sscanf(node->name,"UT%2u_",&id)!=1 ||
                   id>=jointCount || assigned[id])throw std::runtime_error("Invalid rig hierarchy");
                assigned[id]=true;
                palette[j]=id;
                target.bind[body][id]=Matrix(node).point();
            }
        }
        const auto base=static_cast<std::uint32_t>(target.vertices.size());
        for (std::size_t i=0;i<pos->count;i++) {
            const auto p=fetch(pos,i),normal=fetch(norm,i);
            Vertex v{matrix.point(p),matrix.normal(normal),0xff000000u|rgb,kind};
            if(uv) {
                float point[2]{};
                if(!cgltf_accessor_read_float(uv,i,point,2))throw std::runtime_error("Invalid texture coordinates");
                for(int j=0;j<2;++j) {
                    if(!std::isfinite(point[j]) || point[j]<-.0001f || point[j]>1.0001f)
                        throw std::runtime_error("Atlas coordinate outside the unit square");
                    v.uv[j]=std::uint16_t(std::round(std::clamp(point[j],0.f,1.f)*65535));
                }
            }
            if(colors) {
                float c[4]{0.f,0.f,0.f,1.f};
                if(!cgltf_accessor_read_float(colors,i,c,4))throw std::runtime_error("Invalid painted color");
                auto byte=[](float x){return static_cast<unsigned>(std::round(255*std::sqrt(std::clamp(x,0.f,1.f))));};
                const auto ao=static_cast<unsigned>(std::round(255*std::clamp(c[3],0.f,1.f)));
                v.color=ao<<24|byte(c[0])<<16|byte(c[1])<<8|byte(c[2]);
            }
            if(body>=0) {
                cgltf_uint indices[4]{};
                float blend[4]{};
                if(!cgltf_accessor_read_uint(joints,i,indices,4) || !cgltf_accessor_read_float(weights,i,blend,4))
                    throw std::runtime_error("Missing skin data");
                for(int j=0;j<4;j++) {
                    if(indices[j]>=jointCount || !(blend[j]>=0 && blend[j]<=1))
                        throw std::runtime_error("Invalid joint or weight");
                    v.joints|=palette[indices[j]]<<(8*j);
                    v.weights|=std::uint32_t(std::round(255*blend[j]))<<(8*j);
                }
                if(!v.weights)throw std::runtime_error("Unbound character vertex");
            }
            if(glove) {
                if(!gripLane(v))throw std::runtime_error("Glove vertex outside the hand or wrist");
                target.grips.push_back({fold.pose(matrix,p,normal,i),grasp.pose(matrix,p,normal,i)});
                const auto index=static_cast<std::uint32_t>(target.grips.size());
                v.uv={std::uint16_t(index),std::uint16_t(index>>16)};
            } else if(uv && gripLane(v))throw std::runtime_error("Hand UVs conflict with grip indices");
            target.vertices.push_back(v);
        }
        const std::size_t count=prim.indices?prim.indices->count:pos->count;
        for (std::size_t i=0;i<count;i++) {
            const auto ix=prim.indices?cgltf_accessor_read_index(prim.indices,i):i;
            if (ix>=pos->count) throw std::runtime_error("Invalid glTF index");
            target.indices.push_back(base+static_cast<std::uint32_t>(ix));
        }
    }
}
Asset group(std::string_view s) {
    if(s.starts_with("FIR0B_"))return Fir0B;
    if(s.starts_with("FIR0N_"))return Fir0N;
    if(s.starts_with("FIR1B_"))return Fir1B;
    if(s.starts_with("FIR1N_"))return Fir1N;
    if(s.starts_with("FIR2B_"))return Fir2B;
    if(s.starts_with("FIR2N_"))return Fir2N;
    if(s.starts_with("CEDAR0B_"))return Cedar0B;
    if(s.starts_with("CEDAR0N_"))return Cedar0N;
    if(s.starts_with("CEDAR1B_"))return Cedar1B;
    if(s.starts_with("CEDAR1N_"))return Cedar1N;
    if(s.starts_with("CEDAR2B_"))return Cedar2B;
    if(s.starts_with("CEDAR2N_"))return Cedar2N;
    if(s.starts_with("PINE0B_"))return Pine0B;
    if(s.starts_with("PINE0N_"))return Pine0N;
    if(s.starts_with("PINE1B_"))return Pine1B;
    if(s.starts_with("PINE1N_"))return Pine1N;
    if(s.starts_with("PINE2B_"))return Pine2B;
    if(s.starts_with("PINE2N_"))return Pine2N;
    if(s.starts_with("SNAG0B_"))return Snag0B;
    if(s.starts_with("SNAG1B_"))return Snag1B;
    if(s.starts_with("SNAG2B_"))return Snag2B;
    if(s.starts_with("SHIST_"))return Crag;
    if(s.starts_with("SHISTF_"))return CragFar;
    if(s.starts_with("BRACKEN0_"))return BrackenA;
    if(s.starts_with("BRACKEN1_"))return BrackenB;
    if(s.starts_with("BRUSH0_"))return BrushA;
    if(s.starts_with("BRUSH1_"))return BrushB;
    if(s.starts_with("TUFT_"))return Tuft;
    if(s.starts_with("LITTER_"))return Scree;
    if(s.starts_with("CAMP_"))return Camp;
    if(s.starts_with("CACHE_wood_"))return Wood;
    if(s.starts_with("CACHE_fibre_"))return Fibre;
    if(s.starts_with("CACHE_glass_"))return Glass;
    if(s.starts_with("CACHE_ring_"))return Ring;
    if(s.starts_with("GLOAM_body_"))return GloamBody;
    if(s.starts_with("GLOAM_head_"))return GloamHead;
    if(s.starts_with("GLOAM_jaw_"))return GloamJaw;
    if(s.starts_with("GLOAM_tail_"))return GloamTail;
    if(s.starts_with("GLOAM_FL_"))return GloamFL;
    if(s.starts_with("GLOAM_FR_"))return GloamFR;
    if(s.starts_with("GLOAM_BL_"))return GloamBL;
    if(s.starts_with("GLOAM_BR_"))return GloamBR;
    if(s.starts_with("RATCHET_body_"))return RatchetBody;
    if(s.starts_with("RATCHET_head_"))return RatchetHead;
    if(s.starts_with("RATCHET_jaw_"))return RatchetJaw;
    if(s.starts_with("RATCHET_FL_"))return RatchetFL;
    if(s.starts_with("RATCHET_FR_"))return RatchetFR;
    if(s.starts_with("RATCHET_BL_"))return RatchetBL;
    if(s.starts_with("RATCHET_BR_"))return RatchetBR;
    if(s.starts_with("BEAR_body_"))return BearBody;
    if(s.starts_with("BEAR_head_"))return BearHead;
    if(s.starts_with("BEAR_jaw_"))return BearJaw;
    if(s.starts_with("BEAR_FL_"))return BearFL;
    if(s.starts_with("BEAR_FR_"))return BearFR;
    if(s.starts_with("BEAR_BL_"))return BearBL;
    if(s.starts_with("BEAR_BR_"))return BearBR;
    if(s.starts_with("ORISON_"))return Orison;
    if(s.starts_with("UNDERTIDE_"))return Undertide;
    if(s.starts_with("ORRERY_"))return Orrery;
    if(s.starts_with("SUNDIAL_"))return Sundial;
    if(s.starts_with("COROLLA_"))return Corolla;
    if(s.starts_with("NACRE_"))return Nacre;
    if(s.starts_with("RAVEL_"))return Ravel;
    if(s.starts_with("HALLSTEPS_"))return HallSteps;
    if(s.starts_with("BOWER_"))return Bower;
    if(s.starts_with("BREAK_"))return Rainbreak;
    if (s.starts_with("CYB_")) return CyborgBody;
    if (s.starts_with("ALI_")) return AlienBody;
    if (s.starts_with("ROO_")) return RookBody;
    if (s.starts_with("SAI_")) return SailBody;
    if (s.starts_with("PRISM_")) return Prism;
    if (s.starts_with("SPUR_")) return Spur;
    if (s.starts_with("CELL_")) return Supply;
    if (s.starts_with("COVER_") || s.starts_with("CRADLE_")) return Cover;
    if (s.starts_with("BARRIER_")) return Barrier;
    if (s.starts_with("POD_")) return EchoPod;
    if (s.starts_with("VANE_")) return SteelVane;
    if (s.starts_with("LAMELLA_")) return ShellVane;
    if (s.starts_with("EXCHANGE_")) return PowerCell;
    if (s.starts_with("LOCK_")) return AnchorLock;
    if (s.starts_with("WELL_")) return SupplyWell;
    if (s.starts_with("SHUTTER_")) return WellDoor;
    return Station;
}
bool hunterAsset(Asset a) {
    return rigIndex(a)>=0 || a==Prism || a==Spur;
}
auto readGlb(const fs::path& input) {
    cgltf_options options{};cgltf_data* raw=nullptr;
    if (cgltf_parse_file(&options,input.string().c_str(),&raw)!=cgltf_result_success)
        throw std::runtime_error("Cannot parse Blender export "+input.string());
    std::unique_ptr<cgltf_data,decltype(&cgltf_free)> data(raw,cgltf_free);
    if(data->file_type!=cgltf_file_type_glb || data->buffers_count!=1 || data->buffers[0].uri)
        throw std::runtime_error("Expected a self-contained .glb");
    if(cgltf_load_buffers(&options,data.get(),nullptr)!=cgltf_result_success ||
       cgltf_validate(data.get())!=cgltf_result_success)
        throw std::runtime_error("Invalid glTF buffers");
    return data;
}
// The island has slopes above the station's walkable floors. Bake the
// overhead surfaces directly from the visible mesh. The smallest altitude
// excludes open guardrails, wires and fasteners without replacing round
// equipment by boxes that would hide the gaps between the tanks.
void overhead(World& w,const Scene& s) {
    const auto delta=[](Vec3 a,Vec3 b){return Vec3{a.x-b.x,a.y-b.y,a.z-b.z};};
    const auto square=[](Vec3 v){return v.x*v.x+v.y*v.y+v.z*v.z;};
    auto point=[&](unsigned i){return s.vertices[s.indices[i]].position;};
    for(unsigned k=0;k<s.stationCore;k+=3) {
        const auto a=point(k),b=point(k+1),c=point(k+2);
        if(std::min({a.y,b.y,c.y})<3.85f)continue;
        const float x=(a.x+b.x+c.x)/3,z=(a.z+b.z+c.z)/3;
        if(std::abs(x-1.f)>20.5f||std::abs(z+1.f)>29.5f)continue;
        const auto e=delta(b,a),f=delta(c,a);
        const float area=square({e.y*f.z-e.z*f.y,e.z*f.x-e.x*f.z,e.x*f.y-e.y*f.x});
        const float longest=std::max({square(e),square(f),square(delta(c,b))});
        if(area<.017f*.017f||area<.091f*.091f*longest)continue;
        w.roofs.push_back({a,b,c});
    }
}

void cook(const fs::path& input,const fs::path& out,const fs::path& hunters) {
    auto data=readGlb(input);
    auto cast=readGlb(hunters);
    auto originals=readGlb(hunters.parent_path()/"original-hunters.glb");
    auto wild=readGlb(hunters.parent_path()/"wilds.glb");
    World w; Scene scene;
    std::array<std::vector<const cgltf_node*>,AssetCount> groups;
    constexpr std::array<std::string_view,supplyCount+3> markers={
        "SPAWN_S","SPAWN_N","CELL0","CELL1","CELL2","CELL3","CELL4","BEACON"};
    std::array<bool,markers.size()> seen{};
    for(std::size_t i=0;i<data->nodes_count;++i) {
        const auto& node=data->nodes[i];
        const std::string_view name=node.name?node.name:"";
        if (name.starts_with("COL_")) {collectCollision(w,node,name);continue;}
        const auto marker=std::find(markers.begin(),markers.end(),name);
        if(marker!=markers.end()){
            const auto index=marker-markers.begin();
            if (seen[index]) throw std::runtime_error("Duplicate level marker");
            seen[index]=true;
            const auto p=Matrix(&node).point();
            if(index<2) w.spawns[index]={p,index==0?0.f:std::numbers::pi_v<float>};
            else if(name=="BEACON")w.beacon=p;
            else w.pickups[index-2]=p;
        } else if(node.mesh) {
            const auto id=group(name);
            if(hunterAsset(id))throw std::runtime_error("Hunter mesh in the level file");
            groups[id].push_back(&node);
        }
    }
    for(const auto* file:{cast.get(),originals.get()})for(std::size_t i=0;i<file->nodes_count;++i) {
        const auto& node=file->nodes[i];
        if(!node.mesh)continue;
        const auto id=group(node.name?node.name:"");
        if(!hunterAsset(id))throw std::runtime_error("Non-hunter mesh in the character file");
        groups[id].push_back(&node);
    }
    for(std::size_t i=0;i<wild->nodes_count;++i) {
        const auto& node=wild->nodes[i];
        if(!node.mesh)continue;
        const auto kind=group(node.name?node.name:"");
        if(kind<Fir0B)throw std::runtime_error("Unknown island group "+std::string(node.name?node.name:""));
        groups[kind].push_back(&node);
    }
    for (std::size_t i=0;i<seen.size();++i) if (!seen[i])
        throw std::runtime_error("Missing required marker "+std::string(markers[i]));
    if(std::count_if(w.solids.begin(),w.solids.end(),[](auto& x){return x.shape==Shape::Ramp;})!=2)
        throw std::runtime_error("Tide Station needs both stair colliders");
    for(std::size_t g=0;g<AssetCount;g++){
        auto& d=scene.draws[g];
        d.first=static_cast<std::uint32_t>(scene.indices.size());
        const int rig=rigIndex(Asset(g));
        const auto previous=scene.bind;
        if(g==Station) {
            // Only the small arena needs the painted horizon. Keep the
            // station and roost available under both sets of match rules.
            auto core=std::stable_partition(groups[g].begin(),groups[g].end(),[](const auto* node) {
                std::string_view n=node->name?node->name:"";
                return !n.starts_with("SHORE_")&&!n.starts_with("RIDGE_");
            });
            for(auto p=groups[g].begin();p!=core;++p)appendMesh(scene,**p,rig);
            scene.stationCore=std::uint32_t(scene.indices.size());
            for(auto p=core;p!=groups[g].end();++p)appendMesh(scene,**p,rig);
        } else for(auto* node:groups[g])appendMesh(scene,*node,rig);
        if(g==RookBody || g==SailBody) {
            // Both cyborgs use one set of movement and grip transforms.
            // Replacing a character must never change the other one's bind pose.
            for(unsigned j=0;j<jointCount;++j) {
                const auto a=scene.bind[rig][j],b=previous[rig][j];
                if(std::abs(a.x-b.x)+std::abs(a.y-b.y)+std::abs(a.z-b.z)>.00005f)
                    throw std::runtime_error("Alternate hunter has a different joint pivot");
            }
            scene.bind=previous;
        }
        d.count=static_cast<std::uint32_t>(scene.indices.size())-d.first;
    }
    overhead(w,scene);
    foliage::bake(w,scene);
    auto hash=writeContent(out,w,scene);
    auto loaded=readWorld(out);
    auto checked=readScene(out,loaded.fingerprint);
    auto manifest=out;manifest.replace_extension(".json");
    std::ofstream file(manifest);
    file<<"{\n  \"map\": \"Tide Station\",\n  \"version\": 3,\n  \"fingerprint\": \""<<std::hex<<std::setfill('0')<<std::setw(16)<<hash<<"\",\n  \"map_id\": \""<<std::setw(16)<<loaded.mapId<<std::dec
        <<"\",\n  \"colliders\": "<<w.solids.size()<<",\n  \"vertices\": "<<checked.vertices.size()
        <<",\n  \"triangles\": "<<checked.indices.size()/3<<"\n}\n";
    file.close();
    if(!file) throw std::runtime_error("Unable to save content manifest");
    std::cout<<"Tide Station / "<<w.solids.size()<<" colliders / "<<scene.indices.size()/3
             <<" triangles / "<<std::hex<<hash<<"\n";
}
}
int main(int argc,char** argv) {
    try {
        if(argc!=3 && argc!=4) throw std::runtime_error("Usage: undertow_cook <level.glb> <output.utw> [hunters.glb]");
        if(fs::path(argv[2]).extension()!=".utw") throw std::runtime_error("Output must be a .utw file");
        auto hunters=argc==4?fs::path(argv[3]):fs::path(argv[1]).parent_path()/"hunters.glb";
        cook(argv[1],argv[2],hunters);
        return 0;
    } catch(const std::exception& e) {std::cerr<<"Cook failed: "<<e.what()<<'\n';return 1;}
}
