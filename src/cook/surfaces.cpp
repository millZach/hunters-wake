// Decode once when building. Ship a packed mip source with no runtime codecs.
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_HDR
#define STBI_NO_STDIO
#include <stb_image.h>
#include <glm/packing.hpp>
#include <glm/geometric.hpp>
#include <cmath>
#include "ground.hpp"
#include "skylight.hpp"
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>

namespace fs=std::filesystem;
using namespace undertow::surfaces;
namespace {
std::vector<unsigned char> bytes(const fs::path& path) {
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    if(!in || in.tellg()<=0 || in.tellg()>32*1024*1024)throw std::runtime_error("Bad source "+path.string());
    std::vector<unsigned char> b(std::size_t(in.tellg()));
    in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(b.data()),b.size()))throw std::runtime_error("Incomplete source");
    return b;
}
struct Scan {
    int w{},h{},channels{};
    std::unique_ptr<unsigned char,decltype(&stbi_image_free)> pixels{nullptr,stbi_image_free};
    Scan(const fs::path& path) {
        auto b=bytes(path);
        pixels.reset(stbi_load_from_memory(b.data(),int(b.size()),&w,&h,&channels,3));
        if(!pixels || w!=side || std::abs(h-int(side))>4)throw std::runtime_error("Expected a 1K tile at "+path.string());
    }
    const unsigned char* at(unsigned x,unsigned y) const {
        // Some scans have a two-pixel overscan along the vertical axis.
        return pixels.get()+3*(x+w*((2*y+1)*h/(2*side)));
    }
};
// Fit a full bough into the unused lower right of the twig atlas. Use
// the existing scanned needles on the primary fan as well as its tips.
// The left column remains intact for the station and the small sprays.
void bough(unsigned char* color,unsigned char* surface) {
    using glm::vec2;
    static_assert(side==1024);
    auto index=[](int x,int y) {return 4*(y*int(side)+x);};
    for(int y=496;y<1024;++y)for(int x=264;x<1024;++x) {
        const int dst=index(x,y);
        const int src=index(125,193);
        std::copy_n(color+src,3,color+dst);
        color[dst+3]=0;
        std::copy_n(surface+src,4,surface+dst);
    }
    auto sprig=[&](vec2 p,vec2 d,float thickness,float shade) {
        const vec2 n(-d.y,d.x);
        const vec2 axis=d/dot(d,d),cross=n/(dot(d,d)*thickness);
        const float r=length(d)*thickness*.32f+1;
        for(int y=std::max(544,int(std::min(p.y,p.y+d.y)-r));y<std::min(992,int(std::max(p.y,p.y+d.y)+r));++y)
        for(int x=std::max(304,int(std::min(p.x,p.x+d.x)-r));x<std::min(992,int(std::max(p.x,p.x+d.x)+r));++x) {
            const vec2 q=vec2(x+.5f,y+.5f)-p;
            const float t=dot(q,axis);
            if(t<0||t>1)continue;
            const int u=int(139.f-12.f*t+416.f*dot(q,cross));
            const int v=int(451.f-409.f*t);
            if(u<22||u>229||std::abs(u-137)>std::clamp(445-v,19,111))continue;
            const int src=index(u,v),dst=index(x,y);
            const int cover=color[src+3];
            if(cover<=12)continue;
            for(int k=0;k<3;++k)
                color[dst+k]=(unsigned char)std::min(255.f,shade*color[src+k]);
            color[dst+3]=(unsigned char)std::max(cover,int(color[dst+3]));
            std::copy_n(surface+src,4,surface+dst);
        }
    };
    // Fans run in whorls along the rachis. Keep the fork angles and
    // gaps irregular, with fine side tips away from the centre.
    unsigned seed=693719;
    auto unit=[&]() {seed=seed*1664525+1013904223;return float(seed>>8)/16777216.f;};

    auto axis=[](float x) {
        const float t=(x-304)/652;
        return 768.f+36.f*t*(1-t)-9.f*std::sin(t*6.9f);
    };
    for(int x=304;x<942;x++) {
        const float half=1.45f+4.1f*(942-x)/638;
        const int mid=int(axis(float(x)));
        for(int y=mid-int(half);y<=mid+int(half);++y) {
            const int dst=index(x,y);
            std::copy_n(color+index(138,413-((x+y)%44)),3,color+dst);
            color[dst+3]=255;
        }
    }
    sprig({685,axis(685)},{314,-8},.745f,1.f);
    for(int hand:{-1,1})for(int j=0;j<9;++j) {
        const float t=(j+.87f*unit())/9;
        const float x=377+476*t;
        const vec2 base(x,axis(x));
        const float width=(.7f+unit()*.34f)*std::sin(1.62f+.97f*t);
        const float reach=(82+unit()*95)*(1-.32f*t);
        const vec2 run(reach,hand*width*(129+55*unit()));
        sprig(base,run,.61f+.31f*unit(),.64f+.22f*t);
        for(int k:{-1,1}) {
            const vec2 bud=base+run*(.18f+.26f*unit());
            const vec2 lateral(-run.y*k,run.x*k);
            const float along=.341f+.32f*unit();
            const vec2 direction=run*along+lateral*(.19f+.24f*unit());
            const float size=.65f+.29f*unit();
            sprig(bud,direction,size,.82f+.25f*unit());
        }
    }
}
}
int main(int argc,char** argv) try {
    if(argc!=4)throw std::runtime_error("Usage: undertow_surfaces <scan folder> <output.usf> <map.utw>");
    fs::path root=argv[1],target=argv[2];
    std::vector<unsigned char> color(planeBytes),surface(planeBytes);
    for(unsigned i=0;i<layers;i++) {
        const std::string id=names[i];
        if(id=="kestrel") {
            auto tile=bytes(root/"kestrel.skin");
            auto roots=bytes(root/"kestrel.groom");
            if(roots.size()!=4+2*side*side || std::memcmp(roots.data(),"UWG1",4)!=0)
                throw std::runtime_error("Invalid Kestrel hair coverage");
            if(tile.size()!=4+3*side*side || std::memcmp(tile.data(),"UWS1",4)!=0)
                throw std::runtime_error("Invalid Kestrel face tile");
            auto sample=[&](int x,int y) {
                x=std::clamp(x,0,int(side)-1);y=std::clamp(y,0,int(side)-1);
                const auto* c=tile.data()+4+3*(x+y*side);
                return .31f*c[0]+.56f*c[1]+.13f*c[2];
            };
            auto slope=[](float d){return (unsigned char)std::clamp(128.f+1.48f*d,96.f,160.f);};
            for(int y=0;y<int(side);++y)for(int x=0;x<int(side);++x) {
                const auto p=y*side+x;
                const auto j=4*(i*side*side+p);
                std::copy_n(tile.data()+4+3*p,3,color.data()+j);color[j+3]=255;
                surface[j]=slope(sample(x-1,y)-sample(x+1,y));
                surface[j+1]=slope(sample(x,y+1)-sample(x,y-1));
                // Skin roughness is analytic. Use the other two channels for
                // filtered left and right scalp fibres in rest coordinates.
                surface[j+2]=roots[4+p*2];surface[j+3]=roots[5+p*2];
            }
            continue;
        }
        Scan base(root/(id+"_diff_1k.jpg")),normal(root/(id+"_nor_gl_1k.jpg")),arm(root/(id+"_arm_1k.jpg"));
        std::unique_ptr<Scan> alpha;
        if(id=="pine_tree_01_twig" || id=="fern_02" || id=="shrub_03")
            alpha=std::make_unique<Scan>(root/(id+"_alpha_1k.jpg"));
        for(unsigned y=0;y<side;y++)for(unsigned x=0;x<side;x++){
            const auto c=base.at(x,y),n=normal.at(x,y),a=arm.at(x,y);
            const unsigned j=4*((i*side+y)*side+x);
            color[j]=c[0];color[j+1]=c[1];color[j+2]=c[2];color[j+3]=alpha?alpha->at(x,y)[0]:a[0];
            surface[j]=n[0];surface[j+1]=n[1];surface[j+2]=a[1];surface[j+3]=a[2];
        }
        if(id=="pine_tree_01_twig")
            bough(color.data()+4*i*side*side,surface.data()+4*i*side*side);
    }
    std::vector<unsigned char> irradiance;
    // Concrete has no metal response. Use the two unused metalness channels
    // for ground illumination and retain the existing texture-array budget.
    {
        const auto world=undertow::readWorld(argv[3]);
        const auto scene=undertow::readScene(argv[3],world.fingerprint);
        irradiance=Skylight{}.bake(scene);
        GroundContact{{-16,-25},{38,46},0.f}.bake(scene,surface.data()+3);
        GroundContact{{-12,-7},{28,10},3.60f}.bake(scene,surface.data()+4*side*side+3);
    }
    auto hdr=bytes(root/"cannon_2k.hdr");
    int w,h,c;
    std::unique_ptr<float,decltype(&stbi_image_free)> sky(
        stbi_loadf_from_memory(hdr.data(),int(hdr.size()),&w,&h,&c,3),stbi_image_free);
    if(!sky || w!=panoramaW || h!=panoramaH)throw std::runtime_error("Expected a 2K HDR panorama");
    std::vector<std::uint32_t> light(skyBytes/4);
    for(int i=0;i<w*h;i++) {
        const float* p=sky.get()+i*3;
        light[2*i]=glm::packHalf2x16({p[0],p[1]});
        light[2*i+1]=glm::packHalf2x16({p[2],1.f});
    }
    fs::create_directories(target.parent_path());
    std::ofstream out(target,std::ios::binary|std::ios::trunc);
    out.write(reinterpret_cast<const char*>(header.data()),sizeof(header));
    for(auto& plane:{&color,&surface})out.write(reinterpret_cast<const char*>(plane->data()),planeBytes);
    out.write(reinterpret_cast<const char*>(light.data()),skyBytes);
    out.write(reinterpret_cast<const char*>(irradiance.data()),skyFieldBytes);
    out.close();
    if(!out)throw std::runtime_error("Could not write "+target.string());
    std::cout<<layers<<" scanned materials, 2K HDR sky and station skylight ready.\n";
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
