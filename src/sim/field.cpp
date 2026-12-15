#include "undertow/field.hpp"
#include "geometry.hpp"
#include <bit>

namespace undertow {
using namespace sim;
using E=FieldEvent;
const char* eventName(FieldEvent e) {
    constexpr std::array names{"","Wood collected","Fibre collected","Tideglass collected",
        "Recall shelter built","Barricade built","Snare set","Health restored","Echo released",
        "Tideglass bound","More supplies needed","Find camp, shelter or Rain Hall","Find clear, level ground",
        "Already full","Caught in a snare","Snare released","Shorebear struck","Still recovering",
        "Wounded","Hit","Recalled","Nothing in reach","Protected until the hunt","Pulse","Snare triggered","Shorebear down",
        "Already bound for this hunt"};
    static_assert(names.size()==unsigned(E::Bound)+1);
    return unsigned(e)<names.size()?names[unsigned(e)]:"";
}
const char* craftLabel(const Recipe& item,Role role) {
    if(item.action==Evolve)return role==Role::Cyborg?"Orison prism":"Undertide spurs";
    if(item.action==Shroud)return role==Role::Cyborg?"Stillwake":"Brineveil";
    return item.title;
}
void sim::report(Hunter& p,E e) {
    p.pack.event=e;p.pack.eventTime=135;
    ++p.pack.serial;
}

CacheSite resource(const World& w,const Match& m,unsigned id) {
    if(!w.land)return {};
    if(id<cacheCount)return w.land->caches[id];
    if(id<bearOffset)return {w.pickups[id-cacheCount],Material::Glass,1};
    if(id<bearOffset+herdSize)return {m.field.bears[id-bearOffset].feet,Material::Fibre,2};
    return {};
}
int fieldPickup(const World& w,const Match& m,int seat) {
    if(!w.land || seat<0 || seat>1 || (m.phase!=Phase::Prepare&&m.phase!=Phase::Hunt))return noCache;
    const auto& p=m.players[seat];
    if(!p.active||p.vault)return noCache;
    int pick=noCache;
    float best=gatherRange*gatherRange;
    auto visit=[&](unsigned i,Vec3 at) {
        const float dx=at.x-p.feet.x,dz=at.z-p.feet.z,dy=at.y-p.feet.y;
        const float d=dx*dx+dz*dz+dy*dy;
        if(d>best || (m.phase==Phase::Prepare&&!homeSide(w,seat,at.z,0)))return;
        if(!lineOfSight(w,m,eyes(p),above(at,.38f)))return;
        if(p.pack.goods[unsigned(resource(w,m,i).type)]>=bagLimit) {
            if(pick==noCache)pick=-2;
            return;
        }
        best=d;pick=int(i);
    };
    for(unsigned i=0;i<cacheCount;++i)
        if(!m.field.collected(i))visit(i,w.land->caches[i].feet);
    for(unsigned i=0;i<supplyCount;++i)if(m.pickupOwner[i]==-1)visit(i+cacheCount,w.pickups[i]);
    for(unsigned i=0;i<herdSize;++i) {
        const auto& b=m.field.bears[i];
        if(!b.health&&!b.claimed)visit(i+bearOffset,b.feet);
    }
    return pick;
}
bool atCamp(const World& w,const Match& m,int seat) {
    if(!w.land||seat<0||seat>1)return false;
    const auto& p=m.players[seat];
    const auto close=[&](Vec3 v,float radius){
        return flatDistance(p.feet,v)<=radius && std::abs(v.y-p.feet.y)<1.4f;
    };
    return close(w.land->camps[seat],6.45f)||(p.deployed&&close(p.shelter,3.05f))||
           (m.phase==Phase::Hunt&&close(Island::pool,2.48f));
}
bool fieldBuildSite(const World& w,const Match& m,int seat,Vec3& pos,bool ring) {
    if(!w.land||seat<0||seat>1)return false;
    const auto& p=m.players[seat];
    if(!p.active||p.vault||!p.grounded||p.pack.snared)return false;
    const float ahead=ring?1.32f:2.16f;
    pos={p.feet.x+ahead*math::sin(p.yaw),p.feet.y,p.feet.z-ahead*math::cos(p.yaw)};
    const auto& l=*w.land;
    const float rx=ring?.74f:coverHalf.x,rz=ring?.74f:coverHalf.z;
    if(m.phase==Phase::Prepare&&!homeSide(w,seat,pos.z,rz+radius))return false;
    if(flatDistance(pos,w.beacon)<beaconRadius+1.8f)return false;
    for(auto camp:l.camps)if(flatDistance(pos,camp)<2.8f)return false;
    // A wall cannot permanently seal the only bridge. Snares still work.
    if(!ring&&pos.x< -18.f&&pos.x> -55.f&&pos.z>3.5f&&pos.z<11.7f)return false;
    pos.y=l.elevation(pos.x,pos.z);
    // The receiver deck can carry a defense when an entire footprint fits.
    for(const auto& b:w.solids)if(b.shape==Shape::Solid&&b.lo.x<=pos.x-rx&&b.hi.x>=pos.x+rx&&
        b.lo.z<=pos.z-rz&&b.hi.z>=pos.z+rz&&std::abs(b.hi.y-p.feet.y)<.22f)pos.y=b.hi.y;
    if(l.cliff(pos.x,pos.z)||Island::waterAt(pos,0)>pos.y+.02f||pos.y<(ring?.06f:.76f)||std::abs(pos.y-p.feet.y)>.76f)return false;
    if(std::abs(l.elevation(pos.x,pos.z)-pos.y)<eps)
        for(float x:{-rx,rx})for(float z:{-rz,rz})
            if(std::abs(l.elevation(pos.x+x,pos.z+z)-pos.y)>(ring?.21f:.33f))return false;
    const float upper=pos.y+(ring?.19f:coverHalf.y*2);
    bool free=true;
    localSolid(w,m,pos,std::max(rx,rz),[&](const Collider& b) {
        if(overlaps(b,pos,rx,rz)&&b.hi.y>pos.y+eps&&b.lo.y<upper-eps)free=false;
    });
    for(const auto& q:m.players)if(q.active && std::abs(q.feet.x-pos.x)<rx+radius &&
        std::abs(q.feet.z-pos.z)<rz+radius && q.feet.y<upper&&q.feet.y+height(q)>pos.y)free=false;
    for(const auto& row:m.field.rings)for(const auto& t:row)
        if(t.active&&flatDistance(t.at,pos)<1.84f)free=false;
    for(const auto& b:m.field.bears)if(b.health&&flatDistance(pos,b.feet)<1.8f)free=false;
    for(unsigned i=0;i<cacheCount;++i) {
        auto a=l.caches[i].feet;
        if(!m.field.collected(i)&&std::abs(a.x-pos.x)<rx+.31f&&std::abs(a.z-pos.z)<rz+.31f)free=false;
    }
    return free&&lineOfSight(w,m,eyes(p),above(pos,.34f));
}
E craftCheck(const World& w,const Match& m,int seat,const Recipe& r,Vec3& at) {
    if(!w.land||seat<0||seat>1||(m.phase!=Phase::Prepare&&m.phase!=Phase::Hunt))return E::Blocked;
    auto& p=m.players[seat];
    if(!p.active||p.vault||!p.grounded||p.pack.snared)return E::Blocked;
    if((r.action==Evolve||r.action==Shroud)&&p.pack.bonded())return E::Bound;
    if((r.action==Shelter&&(p.deployed||p.recalled))||
        (r.action==Mend&&p.pack.health>=100)||(r.action==Decoy&&p.lure))return E::Full;
    if(r.action==Mend&&p.pack.wound)return E::Guarded;
    if(r.action==Ward||r.action==Bind) {
        const auto& row=r.action==Ward?m.field.walls[seat]:m.field.rings[seat];
        if(std::all_of(row.begin(),row.end(),[](auto& b){return b.active;}))return E::Full;
    }
    for(unsigned i=0;i<3;++i)if(p.pack.goods[i]<r.cost[i])return E::Shortage;
    if(r.atCamp&&!atCamp(w,m,seat))return E::NeedCamp;
    if((r.action==Shelter||r.action==Ward||r.action==Bind)&&!fieldBuildSite(w,m,seat,at,r.action==Bind))return E::Blocked;
    return E::None;
}
void sim::salvage(const World& w,Match& m,int seat,std::uint16_t buttons) {
    auto& p=m.players[seat];auto& bag=p.pack;
    if(p.lure&&!--p.lure){p.lureOrigin={};p.spare=Spare::Unspent;}
    if(buttons&Interact) {
        const auto pick=fieldPickup(w,m,seat);
        if(pick<0)report(p,pick==-2?E::Full:E::Empty);
        else {
            const auto i=unsigned(pick);
            const auto item=resource(w,m,i);
            auto& n=bag.goods[unsigned(item.type)];
            if(i<cacheCount)m.field.collect(i);
            else if(i<bearOffset)m.pickupOwner[i-cacheCount]=std::int8_t(seat);
            else m.field.bears[i-bearOffset].claimed=true;
            n=std::uint8_t(std::min(bagLimit,n+item.amount));
            ++bag.harvests;
            report(p,E(unsigned(E::Wood)+unsigned(item.type)));
        }
    }
    if(std::popcount(unsigned(buttons&craftMask))!=1)return;
    for(auto& r:recipes)if(buttons&r.action) {
        Vec3 at{};
        auto check=craftCheck(w,m,seat,r,at);
        if(check!=E::None){report(p,check);return;}
        for(unsigned i=0;i<3;++i)bag.goods[i]-=r.cost[i];
        ++bag.crafted;
        switch(r.action) {
            case Shelter:p.shelter=at;p.deployed=true;report(p,E::Shelter);break;
            case Ward:case Bind:{
                auto& row=r.action==Ward?m.field.walls[seat]:m.field.rings[seat];
                for(auto& a:row)if(!a.active){a={at,true};break;}
                report(p,r.action==Ward?E::Ward:E::Bind);break;
            }
            case Mend:bag.health=std::uint8_t(std::min(100,bag.health+48));report(p,E::Mended);break;
            case Evolve:case Shroud:
                bag.bond=r.action==Evolve?Bond::Power:Bond::Stealth;
                report(p,E::Evolved);break;
            case Decoy:p.lureOrigin=p.feet;p.lure=lureTicks;p.spare=Spare::Lure;report(p,E::Lured);break;
            default:break;
        }
    }
}
} // namespace undertow
