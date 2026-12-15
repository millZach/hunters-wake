#include "visibility.hpp"
#include "woodland.hpp"
#include "waterline.hpp"
#include "lamp_field.hpp"
#include "../src/cook/skylight.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace undertow;

// The same tree must not change silhouette while turning, crossing a
// bark threshold or rendering its reflection. Only secondary sprays thin.
static void checkStand() {
    Island land;
    land.ground.resize(Island::nx*Island::nz);
    land.grid.resize(Island::cx*Island::cz);
    land.plants.push_back({{5,0,5},.36f,1,Growth::Cedar});
    auto& cell=land.grid[Island::row(5)*Island::cx+Island::col(5)];
    cell.low=-3;cell.high=27;cell.plants={0};
    woodland::Stands stands;
    auto collect=[&](float z,float yaw,bool mirror=false) {
        const glm::vec3 eye(5,2,5+z),look(std::sin(yaw),0,-std::cos(yaw));
        const Frustum fr(glm::perspectiveRH_ZO(1.2f,1.78f,.04f,840.f)*
                         glm::lookAtRH(eye,eye+look,{0,1,0}));
        stands.collect(land,fr,eye,mirror,false,false);
    };
    const auto& base=stands.lists[Cedar2N-Fir0B];
    collect(8.f,0);
    if(base.size()!=1)throw std::runtime_error("Missing primary boughs");
    const auto first=base.front();
    for(float z:{8.f,24.3f,24.5f,35.f,80.7f,81.f,106.f})for(float yaw:{-.65f,.65f}) {
        collect(z,yaw);
        if(base.size()!=1 || base[0].turn!=first.turn || base[0].root!=first.root || base[0].grade.x!=1)
            throw std::runtime_error("Crown shape changed with camera motion");
        const auto widths=foliage::sprays(foliage::band(std::hypot(z,2.f),foliage::variation(0)));
        auto matches=[&](Asset mesh,float width) {
            const auto& layer=stands.lists[mesh-Fir0B];
            return !width?layer.empty():layer.size()==1 && layer[0].turn==first.turn &&
                     layer[0].root==first.root && std::abs(layer[0].grade.x-width)<.0001f;
        };
        if(!matches(Cedar0N,widths.fine)||!matches(Cedar1N,widths.side))
            throw std::runtime_error("Secondary spray lost its attachment");
    }
    collect(24.3f,0,true);
    if(base.size()!=1||base.front().turn!=first.turn)
        throw std::runtime_error("Water reflected a different tree");

    // A ridge can hide the stand. A gap through it must restore the tree,
    // including when the centre of the cell is still hidden.
    for(int j=0;j<Island::nz;++j)for(int i=0;i<Island::nx;++i) {
        const int z=Island::minZ+j*Island::spacing;
        if(z>=39&&z<=73)land.ground[j*Island::nx+i]=35.f;
    }
    collect(100.f,0);
    if(!base.empty())throw std::runtime_error("Hidden stand submitted");
    for(int j=0;j<Island::nz;++j)
        land.ground[j*Island::nx+(8-int(Island::minX))/Island::spacing]=0;
    collect(100.f,0);
    if(base.empty())throw std::runtime_error("A gap in the ridge lost a visible stand");
}

int main() try {
    checkStand();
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
    bones[12][3].z=.556f;
    check({{0,3}});
    bones[12][3].z=.592f;
    check({});
    bones[12][3].z=0;
    bones[12][3].x=.714f;
    check({{0,3}});
    bones[12][3].x=.86f;
    check({});
    // A near-camera cut through the lower shoulder rim left an isolated
    // arc over the wrist. Keep the forearm, and the complete remote mesh.
    Scene shell;
    for(const auto& [height,kind]:{std::pair{1.08f,29u},{1.26f,29u},{1.26f,55u}}) {
        for(Vec3 p:{Vec3{.36f,height,.5f},Vec3{.38f,height,.5f},Vec3{.38f,height+.05f,.5f}}) {
            shell.indices.push_back(std::uint32_t(shell.vertices.size()));
            shell.vertices.push_back({p,{},0,kind,7,255});
        }
    }
    shell.draws[AlienBody]={0,9};
    Visibility cover;
    const auto parts=cover.partition(shell);
    bones[7][3].y=-1;
    cover.firstPerson[1].collect(draws,glm::mat4(1),bones);
    if(draws.size()!=1||draws[0].count!=3||parts.at(draws[0].first)!=0||
       !std::equal(shell.indices.begin(),shell.indices.end(),parts.begin()))
        throw std::runtime_error("Incomplete first-person arm or shoulder fragment");
    // The inner elbow overlaps the chest in bind space. The entire
    // sleeve must survive the cut and the torso behind it must not.
    Scene sleeve;
    for(unsigned joint:{7u,2u,10u}) {
        for(Vec3 p:{Vec3{.178f,1.122f,.4f},Vec3{.184f,1.108f,.5f},Vec3{.19f,1.15f,.5f}}) {
            sleeve.indices.push_back(std::uint32_t(sleeve.vertices.size()));
            sleeve.vertices.push_back({p,{},0,40,joint,255});
        }
    }
    sleeve.draws[CyborgBody]={0,9};
    const auto sleeveIds=cover.partition(sleeve);
    bones[10][3].y=-1;
    cover.firstPerson[0].collect(draws,glm::mat4(1),bones);
    std::vector<unsigned> kept;
    for(const auto part:draws)for(unsigned j=0;j<part.count;++j)
        kept.push_back(sleeveIds.at(part.first+j));
    std::sort(kept.begin(),kept.end());
    if(kept!=std::vector<unsigned>{0,1,2,6,7,8})
        throw std::runtime_error("Cut through a sleeve or included the chest");
    bones[10][3].y=0;
    bones[7][3].y=0;
    // A shuffled file must retain the steel frame for both roles. The
    // second range extends that same draw with the complete shell.
    Scene shelter;
    for(unsigned kind:{57,22,38,58,54}) {
        for(Vec3 p:{Vec3{0,0,.2f},Vec3{.07f,0,.2f},Vec3{0,.12f,.2f}}) {
            shelter.indices.push_back(std::uint32_t(shelter.vertices.size()));
            shelter.vertices.push_back({p,{},0,kind});
        }
    }
    shelter.draws[Cover]={0,15};
    Visibility housing;
    const auto ordered=housing.partition(shelter);
    if(housing.steelCover.first!=0 || housing.steelCover.count!=9 ||
       ordered.at(0)!=3 || ordered.at(3)!=9 || ordered.at(6)!=12 ||
       ordered.at(9)!=0 || ordered.at(12)!=6)
        throw std::runtime_error("Shelter overlay changed the shared frame");
    // Opaque and wind-driven triangles share a cell. The two shadow
    // passes must partition it without changing the normal colour order.
    Scene site;
    for(unsigned code : {4,32,44,1,45,49,49,32}) {
        const auto first=std::uint32_t(site.vertices.size());
        const float z=first>=18?-8.f:.6f;
        for(Vec3 p : {Vec3{0,0,z},Vec3{.04f,0,z},Vec3{0,.04f,z}}) {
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
    // The small triangles above must not leak into the depth batch.
    if(vis.occluders.count)throw std::runtime_error("Primed sub-threshold faces");
    for(auto& v:site.vertices) {v.position.x*=2;v.position.y*=2;}
    const auto primed=vis.partition(site);
    const auto depth=vis.occluders;
    const std::array<unsigned,4> expectedDepth{0,9,15,18};
    if(depth.first!=site.indices.size()||depth.count!=3*expectedDepth.size())
        throw std::runtime_error("Missing opaque face or primed alpha-tested leaf");
    for(unsigned i=0;i<depth.count;++i)
        if(primed.at(depth.first+i)!=expectedDepth[i/3]+i%3)
            throw std::runtime_error("Changed depth batch winding");
    // Project water and concrete through an oblique camera, including
    // a sliver of visible water along either edge of the upper landing.
    World pier;
    pier.solids.push_back({{-11,3.1f,-6},{15,3.6f,2}});
    constexpr float height=3.6f;
    for(float y:{1.3f,3.63f,5.23f,7.f})for(float z:{-1.9f,1.97f,4.2f})
    for(float pitch:{-1.45f,-.48f,0.f,.87f})for(float yaw:{0.f,.84f,2.53f}) {
        const glm::vec3 eye(1.27f,y,z);
        const glm::vec3 forward(std::sin(yaw)*std::cos(pitch),std::sin(pitch),
                                -std::cos(yaw)*std::cos(pitch));
        auto proj=glm::perspectiveRH_ZO(glm::radians(66.f),1.777f,.045f,392.f);
        proj[1][1]*=-1;
        proj[2][0]=-.0009f;proj[2][1]=.00064f;
        const auto camera=proj*glm::lookAtRH(eye,eye+forward,{0,1,0});
        const auto inverse=glm::inverse(camera);
        const auto rows=tideRows(inverse,eye,pier,.75f);
        if(rows.top<0 || rows.bottom>1 || rows.bottom<rows.top)
            throw std::runtime_error("Reflection outside the atlas");
        if(y==5.23f && z<0 && pitch<-1.4f && rows.bottom!=0)
            throw std::runtime_error("Drew the tide through an opaque deck");
        const Frustum clip(camera,rows);
        for(int j=0;j<=36;++j)for(int k=0;k<=24;++k) {
            float row=float(j)/36;
            auto h=inverse*glm::vec4(k/12.f-1,row*2-1,.4f,1);
            glm::vec3 d=glm::vec3(h)/h.w-eye;
            if(d.y>=0)continue;
            auto hit=eye+d*((height-eye.y)/d.y);
            if(y>height&&hit.x>-11&&hit.x<15&&hit.z>-6&&hit.z<2)continue;
            for(float dy:{-.22f,.22f}) {
                const float q=std::clamp(row+dy,0.f,1.f);
                h=inverse*glm::vec4(k/12.f-1,q*2-1,.6f,1);
                if(q<rows.top||q>rows.bottom||!clip.sees(glm::vec3(h)/h.w,glm::vec3(.0003f)))
                    throw std::runtime_error("Wave sampled outside the tide reflection");
            }
        }
    }
    // One 4 m cell spans both sides of a reflection plane. The upper
    // group crosses it at one vertex. A gust can bend the leaf just
    // outside the right clip plane into view.
    Scene layers;
    auto strip=[&](float y,float x,unsigned material,unsigned copies) {
        const auto base=std::uint32_t(layers.vertices.size());
        for(auto p:{Vec3{x,y,.4f},Vec3{x+.12f,y,.4f},Vec3{x,y+.2f,.4f}})
            layers.vertices.push_back({p,{},0,material});
        for(unsigned i=0;i<copies;++i)
            layers.indices.insert(layers.indices.end(),{base,base+1,base+2});
    };
    strip(.1f,0,1,576);strip(.41f,0,1,576);strip(.68f,1.016f,32,1);strip(.62f,2.2f,1,1);
    layers.draws[Station]={0,std::uint32_t(layers.indices.size())};
    vis.partition(layers);
    std::vector<std::uint32_t> cells;
    Visibility::Surfaces visible;
    vis.collect(cells,camera,{0,0,0},.5f);
    vis.surfaces(visible,cells,camera,.5f);
    if(visible.solid.size()!=1 || visible.solid[0].first!=576*3 || visible.solid[0].count!=576*3 ||
       visible.leaves.size()!=1 || visible.leaves[0].first!=1152*3 || visible.leaves[0].count!=3)
        throw std::runtime_error("Missed a crossing triangle or reflected an invisible range");
    vis.surfaces(visible,cells,camera,-1.f);
    if(visible.solid.size()!=1 || visible.solid[0].first!=0 || visible.solid[0].count!=1152*3 ||
       visible.leaves.size()!=1 || visible.leaves[0].first!=1152*3 || visible.leaves[0].count!=3)
        throw std::runtime_error("Close shadows mixed alpha-tested foliage with rigid casters");
    // A bolt below one pixel may collapse in the distance. A wind-cut
    // leaf and even the smallest triangle of the shared ground must survive.
    Scene district;
    for(unsigned material:{1u,32u,64u}) {
        const auto start=std::uint32_t(district.vertices.size());
        for(Vec3 p:{Vec3{.006f,.002f,.41f},Vec3{.011f,.002f,.41f},Vec3{.006f,.009f,.41f}})
            district.vertices.push_back({p,{},0,material});
        district.indices.insert(district.indices.end(),{start,start+1,start+2});
    }
    district.draws[Station]={0,9};
    district.tributary={9,3};
    district.indices.insert(district.indices.end(),{6,7,8});
    const auto distantIndices=vis.partition(district);
    vis.collect(cells,camera,{0,0,0},-1.f);
    vis.surfaces(visible,cells,camera,-1.f,true);
    if(visible.solid.size()!=1 || visible.solid.front().count!=3 ||
       distantIndices[visible.solid.front().first]!=6 || visible.leaves.size()!=1 ||
       distantIndices[visible.leaves.front().first]!=3 || distantIndices[district.tributary.first]!=6)
        throw std::runtime_error("District reduction changed terrain, stream or foliage");
    vis.surfaces(visible,cells,camera,-1.f);
    if(visible.solid.size()!=2 || distantIndices[visible.solid.front().first]!=0)
        throw std::runtime_error("Close approach did not restore district detail");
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
    auto station=shore.pixels;
    const std::array rocks{Plant{{32,0,-35},0,1.36f,Growth::Boulder}};
    shore.addIsland([](float x,float z){return x<-60.f?-3.f:z>0.f?1.f:-.4f;},rocks);
    const int n=Waterline::side;
    if(shore.pixels.size()!=2*n*n||!std::equal(station.begin(),station.end(),shore.pixels.begin()))
        throw std::runtime_error("Island depth changed the station waterline");
    auto tile=[&](int i,int j){return shore.pixels.at(n*n+(n/2+j)*n+n/2+i);};
    if(tile(-103,1)[1]!=0||tile(-102,1)[1]!=3||tile(0,-2)[2]!=8||tile(0,-1)[2]!=4||
       tile(0,-10)[1]!=255||tile(0,0)[2]!=0||tile(0,14)[0]!=tile(0,14)[3]||
       tile(0,0)[0]<=tile(0,0)[3]||tile(0,-6)[0]>=tile(0,-1)[3])
        throw std::runtime_error("Island seabed, fetch distance or shore slope");
    if(tile(54,-45)[2]!=0||tile(54,-45)[0]<=tile(50,-45)[0]||shore.breakers.empty())
        throw std::runtime_error("No shore break at the exposed bank or submerged rock");
    for(const auto& point:shore.breakers)
        if(std::max(std::abs(point.center.x),std::abs(point.center.y))<50.f||
           std::abs(glm::length(point.inward)-1.f)>.0001f)
            throw std::runtime_error("Invalid shore break in sheltered water");
    // A split UV seam is one lamp. Separate lamps on either side of
    // the cell boundary must be visible to both cells, in both directions.
    Scene dock;
    for(float offset : {-.35f,.35f}) {
        for(auto p:{Vec3{0,0,0},Vec3{.1f,0,0},Vec3{0,.4f,0},
                    Vec3{0,.4f,0},Vec3{.1f,0,0},Vec3{.1f,.4f,0}}) {
            p.x+=offset;
            dock.indices.push_back(std::uint32_t(dock.vertices.size()));
            dock.vertices.push_back({p,{},0xffd991,38});
        }
    }
    dock.draws[Station]={0,12};
    LampField field(dock);
    if(field.lamps.size()!=2||field.data.size()%LampField::width)
        throw std::runtime_error("Lamp mesh split at a UV seam");
    for(int x : {63,64}) {
        auto cell=field.data.at(LampField::address(x,4,32));
        const auto at=std::size_t(cell.x);
        if(cell.y!=2||field.data.at(at).x*field.data.at(at+2).x>=0||
           field.data.at(at+1).w!=38||field.data.at(at+3).w!=38)
            throw std::runtime_error("Light disappeared between grid cells");
    }
    if(field.data.at(LampField::address(3,4,32)).y!=0)
        throw std::runtime_error("Lamp spilled into a distant cell");
    // A hooded light beneath the station cannot light the upper deck.
    for(auto& vertex:dock.vertices) {
        vertex.material=8;
        vertex.position.y+=2.26f;
    }
    LampField channel(dock);
    if(channel.data.at(LampField::address(64,7,32)).y!=0||
       channel.data.at(LampField::address(64,6,32)).y!=2)
        throw std::runtime_error("Lamp hood leaked onto the raised walk or clipped its own bay");
    // The cut below the relay deck has two opposing rows of inlaid
    // lights. Check the wall behind each panel and the shared centre.
    for(auto& vertex:dock.vertices) {
        vertex.material=62;
        const float x=vertex.position.x;
        vertex.position={x>0?10.f:5.f,vertex.position.y-1.f,x};
    }
    LampField vault(dock);
    auto panels=[&](int x,int y) {return vault.data.at(LampField::address(x+64,y+4,32)).y;};
    if(panels(3,1)!=0||panels(11,1)!=0||panels(7,4)!=0||panels(7,1)!=2)
        throw std::runtime_error("An inlaid light crossed its backing or fell short of the channel");
    // A freestanding canopy should leave the sunlit side of both edges
    // brighter than its centre. Neither an animated hunter nor its shadow
    // belongs in a permanent skylight bake.
    Scene canopy;
    for(auto p:{Vec3{-9,3,-13},Vec3{9,3,-13},Vec3{9,3,13},
                Vec3{9,3,13},Vec3{-9,3,13},Vec3{-9,3,-13},
                Vec3{-90,5,-90},Vec3{90,5,-90},Vec3{0,5,90}}) {
        canopy.indices.push_back(std::uint32_t(canopy.vertices.size()));
        canopy.vertices.push_back({p});
    }
    canopy.draws[Station]={0,6};
    canopy.draws[AlienBody]={6,3};
    const auto sky=surfaces::Skylight{}.bake(canopy);
    const auto probe=[&](int x,int layer,int component=0) {
        const int col=(layer%4)*120+(x+17)*3,row=(layer/4)*144+26*3;
        return sky.at(4*(row*surfaces::skyFieldW+col)+component);
    };
    std::cout<<"Canopy C, above, L, R, apron, open: "<<int(probe(0,4))<<" "<<int(probe(0,12))<<" "
             <<int(probe(-9,4,1))<<" "<<int(probe(9,4,1))<<" "<<int(probe(0,4,3))<<" "<<int(probe(19,4))<<"\n";
    // The roof covers a known solid angle. Nearly horizontal rays
    // still reach the sky past the open edges. Check both elevations.
    const auto openFraction=[](double h) {
        return 1.-2.*std::atan2(9.*13.,h*std::sqrt(9.*9.+13.*13.+h*h))/std::numbers::pi;
    };
    if(sky.size()!=surfaces::skyFieldBytes||std::abs(probe(0,4)/255.-openFraction(1.5))>.036||
       std::abs(probe(0,4,3)/255.-openFraction(3.-1./6.))>.036||probe(0,12)<250||
       probe(-9,4,1)>=92||probe(9,4,1)<=164||probe(19,4)<250)
        throw std::runtime_error("Canopy skylight disagrees with the open sky or the direction of the edge");
    std::cout<<"Body visibility, reflection planes, draw order, sun casters, water contacts, local lights and skylight passed\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
