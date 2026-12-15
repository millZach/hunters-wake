#include "audio.hpp"
#include "headphones.hpp"
#include "motion.hpp"
#include "telemetry.hpp"
#include "undertow/session.hpp"
#include "undertow/field.hpp"
#include "undertow/cascade.hpp"
#ifndef UNDERTOW_NO_WINDOW
#include <SDL3/SDL.h>
#endif
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <optional>
#include <span>
#include <vector>

namespace undertow {
namespace {
namespace fs=std::filesystem;
constexpr int rate=48000;
constexpr float tau=6.28318531f;
using Samples=std::vector<float>;
enum Clip {Boot,Grate=5,Water=10,Servo=15,Splash=20,Exhale=22,Resonate=25,Strain=26,Gill=27,Sweep=28,Rattle=29,Bough=30,Rasp=Bough+5,Clicks,Hurt,ClipCount=Hurt+6};
// Air over a moving crest. The short, band-limited rush peaks as the
// empty hand crosses the body. No contact transient on this sound.
Samples swipeSound() {
    Samples out(rate*swipeTicks/tickRate);
    std::uint32_t seed=0xa719fe13u;
    float lo=0,mid=0,air=0;
    for(std::size_t k=0;k<out.size();++k) {
        seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
        const float noise=float(seed>>8)*(2.f/16777216.f)-1.f;
        const float t=float(k)/float(out.size());
        const float gust=std::sin(tau*.5f*t);
        const float weight=gust*gust*gust*gust;
        air+=(noise-air)*(.183f+.36f*weight);
        mid+=(air-mid)*(.063f+.113f*weight);
        lo+=(mid-lo)*.037f;
        out[k]=weight*(1.42f*(mid-lo)+.292f*(air-mid));
    }
    return out;
}

Samples wildSound(bool growl,unsigned take=0) {
    // A narrow pulsed airflow through two moving resonances. The other
    // envelope is a handful of leaf clicks in a decaying bed of rain.
    Samples out(std::size_t(rate*(growl?.849f:.309f)));
    unsigned seed=0x5191ef77u+take*0x7f4a7c15u;
    float low=0,mid=0,slow=0,phase=0,crackle=0;
    for(unsigned i=0;i<out.size();++i) {
        const float t=float(i)/rate,u=float(i)/out.size();
        seed=seed*1664525u+1013904223u;
        const float r=float(seed>>8)/8388608.f-1.f;
        low+=.163f*(r-low);mid+=.038f*(low-mid);slow+=.006f*(mid-slow);
        if(growl){
            const float pitch=63.f+25.f*std::sin(u*3.54f)+6.f*std::sin(t*38.f)+slow*54;
            phase+=pitch*tau/rate;
            const float pulse=std::max(0.f,std::sin(phase+.41f*std::sin(phase*.48f)+mid));
            const float throat=.54f*std::sin(phase*2)+.28f*std::sin(phase*3.02f)+.21f*std::sin(phase*5.01f);
            float breath=std::clamp(3.f-3*u,0.f,1.f)*std::min(1.f,t*9.f);
            out[i]=breath*((mid-slow)*1.19f+.149f*throat+(low-mid)*(.054f+.61f*pulse*pulse));
        } else {
            // Compression at the heel and a softer, offset release at the
            // toe. Scatter the transients separately for each leaf sample.
            if((seed>>23)<2+take)crackle=.52f+.42f*r;
            crackle*=.987f+.0018f*float(take);
            float start=std::min(1.f,t*86.f)*std::exp(-(5.9f-.47f*take)*u);
            float end=std::max(0.f,u-.25f-.024f*take);
            float toe=std::min(1.f,end*24.f)*std::exp(-7.1f*end);
            const float pressure=(start+.57f*toe)*(1.f-u*u);
            out[i]=pressure*(low*.316f+(r-low)*(.032f+crackle*.387f)+mid*.569f);
        }
    }
    return out;
}
// Tension in the shoulder catches in a run of short, uneven clicks.
// The warning releases a second, faster train over a rising throat sound.
// Use dry sources here. All distance, masking and stereo cues are applied
// later at the same position as the animal's stride.
Samples ratchetCall(bool warning) {
    auto out=wildSound(true);
    if(!warning)out.resize(std::size_t(rate*.578f));
    const float calls[]{.012f,.075f,.156f,.287f,.347f,.401f,.443f,.482f,.516f};
    unsigned seed=warning?0xc4f92aa1u:0x52c42717u;
    float low=0,high=0;
    for(unsigned i=0;i<out.size();++i) {
        const float t=float(i)/rate,u=float(i)/out.size();
        seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
        const float air=float(seed>>8)*(2.f/16777216.f)-1.f;
        low+=(air-low)*.103f;
        high+=(air-high)*.53f;
        float tap=0;
        for(int j=0;j<(warning?9:4);++j) {
            const float age=t-calls[j];
            if(age<=0.f||age>.124f)continue;
            const float a=age*tau*(1.f-.046f*j);
            const float bone=std::sin(a*(717.f+28.f*std::sin(j*22.71f)))+.57f*std::sin(a*1346.f)+.25f*std::sin(a*1963.f);
            const float onset=std::min(1.f,age*1640.f)*std::exp(-age*91.f);
            const float ring=std::exp(-age*54.f)*std::min(1.f,age*1103.f);
            tap+=(.91f+.24f*std::sin(float(j)*7.24f))*
                 (onset*(.446f*(air-high)+.464f*(high-low))+.243f*ring*bone);
        }
        const float flutter=.59f+.41f*std::cos(154.f*t+7.f*std::sin(9.45f*t));
        const float airValve=(high-low)*flutter*std::sin(u*tau*.5f);
        out[i]=std::min(1.f,4.1f*(1.f-u))*((warning?1.114f:.591f)*out[i]+tap+.161f*airValve);
    }
    return out;
}
// The central patrol has a rough paired rasp with a brief metallic
// resonance under the exhalation. Build the source once, independent of
// the stereo propagation, distance and occlusion used for all wildlife.
Samples gloamRasp() {
    Samples out(std::size_t(rate*.78f));
    unsigned seed=0x9bba13adu;
    float fast=0,slow=0,breath=0,pulse=0,ring=0;
    for(unsigned i=0;i<out.size();++i) {
        seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
        const float t=float(i)/rate,u=float(i)/out.size();
        const float noise=float(seed>>8)*(2.f/16777216.f)-1.f;
        fast+=.39f*(noise-fast);slow+=.051f*(fast-slow);breath+=.011f*(slow-breath);
        const float f=96.f+48.f*std::sin(4.73f*u)+11.f*std::sin(63.f*t)+96.f*breath;
        pulse+=tau*f/rate;
        ring+=tau*(657.f+173.f*std::cos(4.3f*u)+172.f*slow)/rate;
        const float rasp=std::max(.0f,std::sin(pulse*1.014f+slow*3.7f+.37f*std::sin(.53f*pulse)));
        const float rumble=.166f*std::sin(.51f*pulse+slow)+.079f*std::sin(pulse*2.037f);
        const float air=(fast-slow)*(.127f+.52f*rasp*rasp)+(slow-breath)*.67f;
        const float servo=.041f*std::sin(ring+std::sin(pulse))*(1.f-u);
        const float rasping=.54f+.46f*std::sin(10.9f*u+.61f);
        out[i]=std::min(1.f,t*28.f)*std::min(1.f,2.41f*(1.f-u))*
               (rumble+air*(.48f+rasping)+servo);
    }
    return out;
}
Samples readClip(const fs::path& file,int channels) {
    // Only the shipped, canonical 16-bit PCM assets are accepted.
    std::ifstream f(file,std::ios::binary|std::ios::ate);
    char head[44]{};
    const auto end=f.tellg();
    f.seekg(0);f.read(head,44);
    auto field=[&](int start,int count) {
        std::uint32_t n=0;std::memcpy(&n,head+start,count);return n;
    };
    if(!f || std::memcmp(head,"RIFF",4) || std::memcmp(head+8,"WAVEfmt ",8) ||
       field(16,4)!=16 || field(20,2)!=1 || field(22,2)!=channels ||
       field(24,4)!=rate || field(34,2)!=16 || std::memcmp(head+36,"data",4) ||
       end!=std::streamoff(44)+field(40,4) || field(40,4)<512 || field(40,4)>12*1024*1024 ||
       field(40,4)%(channels*2)!=0)
        throw std::runtime_error("Invalid or missing sound "+file.string());
    std::vector<std::int16_t> data(field(40,4)/2);
    if(!f.read(reinterpret_cast<char*>(data.data()),field(40,4)))throw std::runtime_error("Short sound file");
    Samples out(data.size());
    std::transform(data.begin(),data.end(),out.begin(),[](auto x){return x*(1.f/32768);});
    return out;
}
// A stereo bed follows the whole source. Interpolate gains at sample
// rate so a quick turn, a camera cut or a bank crossing cannot click.
struct WaterBed {
    Samples sound;
    std::size_t index{};
    float gain[2]{},target[2]{},low[2]{},clarity{},open{};
    void aim(float volume,float pan,float detail) {
        target[0]=volume*(1-pan);target[1]=volume*(1+pan);
        open=detail;
    }
    float next(int c) {
        gain[c]+=.00021f*(target[c]-gain[c]);
        const float x=sound[index+c];
        low[c]+=.084f*(x-low[c]);
        if(c==1) {
            clarity+=.00018f*(open-clarity);
            index+=2;if(index>=sound.size())index=0;
        }
        return std::lerp(low[c],x,clarity)*gain[c];
    }
};

struct Voice {
    int clip{-1};
    float age{},speed{1},gainL{},gainR{},delayL{},delayR{},lpL{},lpR{},filterL{},filterR{};
    float pinna{},notch{};
    ears::Source direction;
};
struct Tone {float hz{},length{},t{},gain{},bend{},pan{};};
struct Place {
    float pan{},gain{},rear{},height{};
    bool blocked{},inWorld{};
    glm::vec3 origin{};
};
float sample(const Samples& data,float at) {
    if(at<0.f || at>=float(data.size()-1))return 0.f;
    const auto i=static_cast<std::size_t>(at);
    return std::lerp(data[i],data[i+1],at-float(i));
}
// Assemble the injured hunter's breath once at load time. A short suit
// movement follows the start of a human breath. The alien has two airways
// with a low, irregular flutter under the sharper gill sound.
Samples hurtBreath(const std::array<Samples,ClipCount>& clips,bool alien,int take) {
    struct Take {
        float duration,rateAir,rateBody;
        float exhaleStart,exhaleLevel,gillStart,gillLevel,strainStart,strainLevel;
    };
    constexpr Take takes[]={
        {.261f,.910f,.800f,.093f,.68f,.122f,.56f,.051f,.285f},
        {.368f,1.077f,.64f,.123f,.79f,.191f,.68f,.103f,.363f},
        {.542f,.826f,.887f,.074f,.89f,.116f,.65f,.024f,.372f}
    };
    const auto& k=takes[take];
    const float length=k.duration+(alien?.046f:0.f);
    Samples out(std::size_t(rate*length));
    const auto& air=clips[alien?Gill:Exhale+take];
    const auto& body=clips[alien?Strain:Servo+take+1];
    for(unsigned i=0;i<out.size();++i) {
        const float t=float(i)/rate;
        const float x=sample(air,rate*(k.rateAir*t+(alien?k.gillStart:k.exhaleStart)));
        const float y=sample(body,rate*(k.rateBody*t+(alien?k.strainStart:-.034f)));
        const float env=std::min(1.f,t/.026f)*std::min(1.f,(length-t)/(length*.52f));
        if(alien) {
            const float pulse=std::sin(tau*(41+17*take)*t+1.6f*std::sin(t*18.3f));
            out[i]=env*((x*k.gillLevel+y*k.strainLevel)*(.827f+.37f*pulse)+
                        .136f*sample(air,rate*(.56f*t+.189f)));
        } else out[i]=env*(x*k.exhaleLevel+y*.35f);
    }
    return out;
}
bool sheltered(Vec3 p) {
    return (p.x>-11 && p.x<15 && std::abs(p.z+2)<4.2f && p.y<3.1f) ||
           (std::abs(p.x-.5f)<8.f && std::abs(p.z+2)>18.f && p.y<4.5f);
}
}

class Mixer {
    const World& world;
    ears::Field field;
    Samples rain,shore;
    WaterBed falls,creek;
    std::array<Samples,ClipCount> clips;
    std::array<Voice,36> voices{};
    std::array<Tone,20> notes{};
    std::array<std::array<float,2>,5189> delay{};
    std::array<float,2> walked{},rainLow{};
    float roof{},gain{},track{},pitch{},pulseMix{},breath{},surf{},gust{},wash{},wind{};
    float exertion{},interval{},lockRhythm{};
    std::array<float,2> surfLow{};
    unsigned pant{},shoreIndex{},lastStrain{};
    std::uint32_t head{},index{},effect{},foot[2]{},sampleIndex{};
    std::array<std::uint32_t,supplyCount> liftAt{};
    Match last{};
    bool started{};
    Place local{0,1};
    View::Cue cue{};
    std::optional<glm::vec3> cueOrigin;
    using Hint=View::Cue::Hint;
    void caption(const View& v,const char* text,int priority,Place source,float level,
                 bool direction=true,Hint hint=Hint::None) {
        // Use the signal at the listener, before the user's master fader.
        // Mask quiet movement and reduce intelligibility through cover.
        const auto now=v.match.tick;
        if(!v.captions || level*source.gain*(source.blocked?.68f:1.f)<.067f)return;
        if(now<cue.until && cue.priority>priority)return;
        cue={text,nullptr,now+(priority<=1?49u:75u),priority,hint};
        cueOrigin.reset();
        if(direction&&source.inWorld)cueOrigin=source.origin;
    }
    void chime(const View& v,const char* text,int priority=2) {
        caption(v,text,priority,local,1.f,false);
    }
    void tone(float hz,float seconds,float volume,float chirp=0,float pan=0) {
        notes[effect++%notes.size()]={hz,seconds,0,volume,chirp,pan};
    }
    Place locate(const View& v,int seat) const {
        if(seat==v.seat)return local;
        const auto& p=v.match.players[seat];
        auto where=spatial(v,bodyOrigin(p));
        where.origin.y=p.feet.y+(p.crouched?.828f:1.267f);
        return where;
    }
    Place spatial(const View& v,Vec3 b) const {
        auto a=bodyOrigin(v.match.players[v.seat]);
        const auto d=xyz(b)-xyz(a);
        const float dist=std::max(.1f,glm::length(d));
        if(dist>26.f&&v.match.wild)return {};
        const float right=(d.x*std::cos(v.yaw)+d.z*std::sin(v.yaw))/dist;
        const float front=(d.x*std::sin(v.yaw)-d.z*std::cos(v.yaw))/dist;
        a.y+=v.match.players[v.seat].crouched?eyeLow:eyeStanding;
        b.y+=.32f;
        const bool blocked=!lineOfSight(world,v.match,a,b);
        const float falloff=std::max(0.f,1.f-dist/26.f)/(1.f+.078f*dist);
        return {std::clamp(right,-1.f,1.f),falloff*(blocked?.37f:1.f),
                std::max(0.f,-front),d.y/dist,blocked,true,xyz(b)};
    }
    void play(int clip,Place p,float level,float speed=1.f) {
        if(p.gain<.002f)return;
        auto& q=voices[index++%voices.size()];
        q={};q.clip=clip;q.speed=speed;
        const float g=level*p.gain;
        if(p.inWorld && field.ready()) {
            q.direction.active=true;
            q.direction.origin=p.origin;
            q.gainL=q.gainR=g;
            q.filterL=q.filterR=p.blocked?.114f:.936f;
            return;
        }
        // The speaker mix keeps its panning and short propagation delay.
        // The player's own steps and equipment stay local in both mixes.
        q.gainL=g*std::sqrt(1-.73f*p.pan);
        q.gainR=g*std::sqrt(1+.73f*p.pan);
        q.delayL=std::max(0.f,29*p.pan)*speed;
        q.delayR=std::max(0.f,-29*p.pan)*speed;
        const float cut=p.blocked?.114f:std::clamp(.89f-.58f*p.rear+.18f*p.height,.22f,.98f);
        q.filterL=cut*(1-.62f*std::max(0.f,p.pan));
        q.filterR=cut*(1+.62f*std::min(0.f,p.pan));
        // A short reflection off the outer ear shifts with elevation. Scale
        // the tap in output samples so pitch variations keep their bearing.
        q.pinna=.28f*std::min(1.f,2.3f*std::abs(p.height))*(p.blocked?.22f:1.f);
        q.notch=std::lerp(5.87f,2.82f,std::clamp(.5f+1.5f*p.height,0.f,1.f))*speed;
    }
    static int surface(Vec3 at,float water) {
        if(at.y<water)return Water;
        if(at.y>.03f && at.y<3.59f && at.x>-.2f && at.x<3.8f)return Grate;
        return Boot;
    }
    void step(const View& v,Place source,Role role,Vec3 point,float weight,unsigned count,int seat,bool splash,bool own) {
        // Permute each set of five contacts in a different order. Both
        // real steps and a lure use the same surface and mechanical layers.
        std::uint32_t seed=0xb5297a4du*(count/5+1)+0x68e31da4u*unsigned(seat);
        seed=(seed^(seed>>16))*0x7feb352du;
        const int variant=int(((count%5)*(1+(seed>>27)%4)+(seed>>11))%5);
        seed=(seed^((count+1)*0x9e3779b9u))*0xa24baed5u;
        seed^=seed>>15;
        const float side=(count&1)?-1.f:1.f;
        const float pitch=(role==Role::Alien?.781f:1.016f)+.001f*float(int((seed>>17)%132)-66)+.012f*side;
        const auto& m=v.match;
        const float water=m.wild?Island::waterAt(point,m.water):m.water;
        const bool station=std::abs(point.x-3.f)<=20.f&&std::abs(point.z+2.f)<=24.f;
        const bool hall=point.x<-17.f&&point.x>-57.f&&std::abs(point.z-6.6f)<3.4f&&point.y>.32f;
        const bool natural=m.wild&&!station&&!hall;
        const int floor=natural&&point.y>=water?Boot:surface(point,water);
        if(!own)source.origin.y=std::max(source.origin.y,water);
        if(own)source.pan=side*(.126f+.0016f*float(seed%42));
        const float level=weight*(.921f+.0028f*float((seed>>8)%54));
        const int under=int((variant+1+(seed>>4)%4)%5);
        float contact=level;
        if(natural&&floor==Boot) {
            // Use the actual landing, including a lure's origin. Saturated
            // banks have a short suction sound. Needle beds deaden the boot
            // and add a second scrape as the foot leaves the ground.
            const auto& land=*world.land;
            const float cover=land.canopy(point);
            const float bank=std::clamp(1.f-(point.y-water)*1.91f,0.f,1.f);
            const float rock=std::abs(land.soil(point.x+.24f,point.z)-land.soil(point.x-.24f,point.z))+
                             std::abs(land.soil(point.x,point.z+.24f)-land.soil(point.x,point.z-.24f));
            const float soft=(1.f-std::clamp((rock-.17f)*2.f,0.f,1.f))*(.48f+.52f*cover);
            contact*=.838f-.419f*soft-.13f*bank;
            play(Bough+under,source,level*(.172f+.58f*soft)*(1.f-.71f*bank),pitch*(.82f+.095f*variant));
            if(bank>.03f)play(Water+under,source,bank*.246f*level,pitch*.79f);
            if(rock>.31f)play(Boot+under,source,level*(own?.04f:.114f),pitch*1.48f);
        }
        if(own&&m.wild)contact*=natural&&floor==Boot?.612f:.81f;
        const float impact=(floor==Grate?.398f:.493f)*contact;
        play(floor+variant,source,impact,pitch);
        if(!own)caption(v,floor==Water?"Splashing":floor==Grate?"Metal steps":"Footsteps",1,source,impact);
        if(floor==Water) {
            if(splash)play(Splash+(seed%2),source,.176f*level,.851f+.038f*float(under));
        } else if(role==Role::Cyborg) {
            play(Servo+under,source,.119f*contact,pitch*.89f);
        } else {
            play(Boot+under,source,.153f*contact,pitch*.672f);
        }
    }
    // The case moves after contact. Keep the ram and hatch noise at the
    // well even if the player has already run past it or turned around.
    void lifts(const View& v) {
        const auto& m=v.match;
        for(std::size_t i=0;i<liftAt.size();++i) {
            auto& tick=liftAt[i];
            if(m.pickupOwner[i]<0) {tick=0;continue;}
            if(last.pickupOwner[i]<0)tick=m.tick;
            if(!tick)continue;
            auto crosses=[&](float seconds) {
                auto at=tick+std::uint32_t(std::lround(seconds*tickRate));
                return last.tick<at && m.tick>=at;
            };
            const auto& pos=world.pickups[i];
            const bool wet=m.water>pos.y+.083f;
            if(crosses(View::liftStart))
                play(Servo+1,spatial(v,pos),wet?.14f:.252f,.83f+.032f*float(i%4));
            if(wet && crosses(View::liftStart+.131f))
                play(Splash+int(i%2),spatial(v,pos),.262f,.846f);
            if(crosses(View::lidClosed)) {
                const auto place=spatial(v,pos);
                play(Grate+3,place,wet?.087f:.217f,wet?.603f:.871f);
                play(Servo+4,place,wet?.062f:.166f,wet?.78f:1.127f);
                tick=0;
            }
        }
    }
    void wildEvents(const View& v) {
        const auto& m=v.match;const auto& self=m.players[v.seat];const auto& was=last.players[v.seat];
        const auto& pack=self.pack;
        for(unsigned i=0;i<herdSize;++i) {
            const auto& b=m.field.bears[i];const auto& prior=last.field.bears[i];
            if(!prior.health||std::abs(b.feet.x-self.feet.x)>27||std::abs(b.feet.z-self.feet.z)>27)continue;
            const auto source=spatial(v,b.feet);
            const bool cat=isGloam(i);
            const int call=cat?Rasp:Rattle;
            if(b.warn&&!prior.warn) {
                const float level=cat?.745f:.82f;
                play(call,source,level,.914f+.041f*float(i%4));
                play(cat?Servo+2:Strain,source,cat?.151f:.173f,.68f);
                caption(v,cat?"Gloam growl":"Ratchet rattle",5,source,level);
            } else if(b.health<prior.health) {
                play(call,source,.51f,b.health?1.28f:.672f);
                if(!b.health)play(Boot+3,source,.56f,.57f);
            } else if(b.target>=0&&prior.target!=b.target) {
                const float level=cat?.46f:.728f;
                play(cat?Rasp:Clicks,source,level,cat?1.237f:1.06f);
                caption(v,cat?"Gloam rasp":"Ratchet clicks",3,source,level);
            }
            if((b.stride<3.141593f)!=(prior.stride<3.141593f)&&!b.bound&&b.health) {
                play(Boot+int(i%5),source,cat?.24f:.341f,.576f+.046f*float(i%3));
                play(Bough+int((i+m.tick)%5),source,cat?.289f:.337f,.704f+.026f*float(i%4));
                if(cat&&b.stride<3.141593f)play(Servo+1,source,.112f,.762f);
                caption(v,cat?"Soft steps":"Heavy steps",1,source,.34f);
            }
        }
        if(pack.event!=FieldEvent::None&&pack.serial!=was.pack.serial) {
            chime(v,eventName(pack.event),pack.snared?5:2);
            if(pack.harvests>was.pack.harvests) {
                play(Bough,local,.46f,1.06f);
                play(Servo+4,local,.22f,1.31f);
                tone(pack.event==FieldEvent::Glass?1142.f:573.f,.153f,.046f,177);
            } else if(pack.crafted>was.pack.crafted) {
                play(Grate+3,local,.294f,.71f);play(Servo+1,local,.363f,1.13f);
                if(!was.pack.bonded()&&pack.bonded()){tone(513,.74f,.081f,82);tone(768,.94f,.056f,127);}
            } else if(pack.event==FieldEvent::Shortage||pack.event==FieldEvent::Empty||
                      pack.event==FieldEvent::Blocked||pack.event==FieldEvent::Full)tone(161,.106f,.046f,-18);
        }
        if(pack.wound>was.pack.wound) {
            // Local only, just like exertion. Do not give a hidden player
            // away or mix two breaths when a sprint coincides with a wound.
            const bool alien=self.role==Role::Alien;
            const int take=was.pack.health>74?0:was.pack.health>43?1:2;
            const float pace=alien?(m.roster.sail?1.059f:.891f):(m.roster.rook?.86f:1.04f);
            play(Boot+take,local,.52f,.638f+.05f*take);
            play(Hurt+(alien?3:0)+take,local,.443f,pace);
            tone(85,.38f,.12f,-67);
            interval=std::max(interval,.69f);
        }
        if(pack.snared>was.pack.snared){play(Servo+3,local,.611f,.655f);tone(368,.62f,.076f,-255);}
        for(int i=0;i<2;++i) {
            auto& p=m.players[i];
            if(p.pack.hit>last.players[i].pack.hit) {
                const auto source=locate(v,i);
                if(p.role==Role::Alien) {
                    play(Boot+4,source,.52f,.589f);
                    play(Sweep,source,.286f,1.19f);
                } else {
                    play(Resonate,source,.358f,p.pack.empowered()?1.311f:1.093f);
                    play(Servo+2,source,.322f,.769f);
                }
                if(v.seat==i)tone(p.role==Role::Alien?112.f:561.f,.173f,.061f,-142.f);
            }
        }
    }
    void events(const View& v) {
        const auto& m=v.match;
        const auto& me=m.players[v.seat];
        if(!v.captions || cue.until<=m.tick || m.phase==Phase::Result)cue={};
        if(!started || !v.connected || m.round!=last.round || m.tick<last.tick) {
            cue={};
            walked.fill(.38f);foot[0]=foot[1]=0;
            lastStrain=0;exertion=interval=0;pant=0;
            liftAt.fill(0);
            last=m;started=v.connected;
            return;
        }
        if(m.wild&&m.tick>last.tick)wildEvents(v);
        if(m.tick>last.tick && m.phase!=Phase::Result) {
            lifts(v);
            // Only the owner hears breath between strides. Remaining still
            // while recovering does not disclose a concealed player.
            const float seconds=dt*float(std::min(10u,m.tick-last.tick));
            const float speed=std::hypot(me.velocity.x,me.velocity.z);
            const bool running=!me.crouched && (speed>(me.splashing?3.13f:4.81f) || me.vault);
            exertion=std::clamp(exertion+seconds*(running?.238f:-.128f),0.f,1.f);
            interval-=seconds;
            if(exertion>.47f && interval<=0.f) {
                // Let nearby contacts and water cues through the exertion
                // layer. A breath never reveals an otherwise hidden opponent.
                unsigned seed=(pant+1u)*0x85ebca6bu+unsigned(v.seat)*1399u;
                seed=(seed^(seed>>15))*0x27d4eb2du;
                const float pace=.918f+.00065f*float(seed&255);
                const bool alien=me.role==Role::Alien;
                const float amount=(running?1.f:.711f)*(.034f+.119f*exertion);
                play(alien?Gill:Exhale+(pant*2)%3,local,amount*(alien?.83f:1.f),pace);
                interval=(alien?3.12f:2.83f)-.95f*exertion+.0026f*float((seed>>13)&255);
                ++pant;
            }
        }
        if(m.phase!=last.phase) {
            if(m.phase==Phase::Hunt) {
                chime(v,"Hunt bell",4);
                tone(103,2.1f,.122f,-1.2f);tone(156,1.93f,.077f,1);
                tone(301,.78f,.033f);play(Grate+2,local,.231f,.57f);
                play(Grate+3,local,.14f,.342f);
            }
            if(m.phase==Phase::Result) {
                tone(m.winner==v.seat?196.f:98.f,1.93f,.084f);
                tone(m.winner==v.seat?294.f:73.f,2.38f,.057f);
            }
        }
        if(beaconActive(m)&&!beaconActive(last)){
            chime(v,"Beacon bell",4);
            const auto at=spatial(v,world.beacon);
            // Partials of the station bell. Keep its tail in the lane
            // above the listener even when a ceiling muffles its attack.
            for(float f:{216.f,321.f,488.f,750.f,964.f})
                tone(f,2.44f,21.f/f,0,at.pan*.74f);
            play(Grate+2,at,.49f,.59f);
        }
        if(beaconActive(m)) {
            // The receiver clicks once per earned second, with a rising
            // interval for the last two. Use crossed thresholds rather
            // than exact ticks so the two network seats hear the same beat.
            for(int i=0;i<2;++i) {
                const int count=m.control[i]/tickRate;
                const bool first=m.control[i]&&!last.control[i];
                if(!first && count<=last.control[i]/tickRate)continue;
                const auto at=spatial(v,world.beacon);
                const auto role=m.players[i].role;
                const float pitch=(role==Role::Cyborg?430.f:287.f)*(1.f+.061f*count);
                chime(v,"Beacon chime");
                tone(pitch,.335f,i==v.seat?.059f:.072f,-4,at.pan*.72f);
                if(count>=beaconGoal/tickRate-2)
                    tone(1.494f*pitch,.47f,.054f,-7,at.pan*.72f);
            }
        }
        if(m.phase==Phase::Prepare && m.remaining<=180 && (m.remaining+59)/60!=(last.remaining+59)/60)
            {
                chime(v,"Countdown");
                play(Grate+4,local,.177f,1.187f);tone(264,.34f,.052f);
            }
        if(!last.players[v.seat].carrying && me.carrying) {
            chime(v,"Cell chime");
            tone(647,.18f,.035f,326);play(Servo+4,local,.28f,1.26f);
        }
        for(int i=0;i<2;++i) if(m.phase==Phase::Prepare && m.players[i].ready&&!last.players[i].ready) {
            chime(v,"Ready tone");
            tone(i==v.seat?542.f:723.f,.18f,.071f,50);
        }
        const bool newTrack=focusWarning(m,m.players[1-v.seat])>0 &&
                            !focusWarning(last,last.players[1-v.seat]);
        if((me.focus>0 && !last.players[v.seat].focus)||newTrack)lockRhythm=0;
        if(newTrack) {
            caption(v,"Tracking warning",4,local,1.f,false,Hint::Tracking);
            tone(265,.22f,.046f,114);play(Servo+2,local,.17f,.69f);
        }
        for(int i=0;i<2;i++) {
            const auto& p=m.players[i];const auto& was=last.players[i];
            const auto source=locate(v,i);
            if(p.swipe && !was.swipe) {
                auto wind=source;
                if(i==v.seat)wind.pan=.154f;
                play(Sweep,wind,.369f,.971f+.018f*((m.tick/7)%5));
                if(i!=v.seat)caption(v,"Swipe",2,source,.369f);
            }
            if(p.reachAge && !was.reachAge && (!lastStrain||m.tick-lastStrain>48)) {
                lastStrain=m.tick;
                if(i!=v.seat)caption(v,"Rasp",4,source,.489f);
                play(Strain,source,.489f,.96f+.031f*float(m.tick%5));
            }
            if(m.phase!=last.phase && m.outcome==Outcome::Contact && i==m.winner) {
                play(Boot+4,local,.679f,.615f);
                play(Servo+2,local,.257f,.619f);
                play(Grate+3,local,.148f,.452f);
                tone(88.f,.391f,.126f,-83.f);
                if(v.seat!=i)play(Exhale+2,local,.318f,1.26f);
            }
            if(p.focus>0 && !was.focus && i==v.seat)
                play(Servo+4,local,.136f,1.48f);
            if(p.carrying&&!was.carrying) {
                play(Servo+3,source,.39f,hasLure(p)?1.31f:.87f);
                play(Grate,source,.18f,.83f);
            }
            if(p.vault && !was.vault) {
                play(Grate+2,source,.216f,.79f);
                if(i!=v.seat)caption(v,"Clatter",1,source,.216f);
            }
            if(was.vault>vaultTicks/3 && p.vault<=vaultTicks/3 && p.vault)
                play(Boot+1,source,.431f,.85f);
            if(sidestepping(p)&&!sidestepping(was))play(Servo+1,source,.343f,1.163f);
            if(p.lure && !was.lure)play(Servo+4,source,.27f,1.46f);
            if(p.spare==Spare::Seals && was.spare!=Spare::Seals) {
                play(Servo+2,source,.29f,.79f);play(Grate+3,source,.15f,1.24f);
                caption(v,"Tide seals",2,source,.29f,i!=v.seat);
            }
            if(i==v.seat && was.seals && !p.seals && p.spare==Spare::Seals) {
                play(Servo+2,local,.163f,1.35f);
                caption(v,"Seals empty",2,local,.163f,false);
            }
            const auto beat=lureBeat(p);
            if(m.phase==Phase::Hunt && beat>=0 && beat!=lureBeat(was)) {
                auto f=spatial(v,p.lureOrigin);
                f.origin=xyz(p.lureOrigin)+glm::vec3(0,.094f,0);
                step(v,f,p.role,p.lureOrigin,.922f,unsigned(beat)+unsigned(m.round)*11u,i,true,false);
            }
            if(p.deployed&&!was.deployed) {
                play(Grate+1,source,.43f,.66f);play(Servo+2,source,.26f,.52f);
                tone(98,.44f,.139f*source.gain,-60,source.pan);
                caption(v,"Shelter latch",2,source,.43f,i!=v.seat);
            }
            if(veiled(p)&&!veiled(was)) {
                caption(v,"Pulse",4,source,.529f,i!=v.seat,i==v.seat?Hint::Pulse:Hint::None);
                play(Resonate,source,.529f,1.02f);
                tone(104,.94f,.048f*source.gain,32,source.pan);
                play(Splash,source,.18f,1.33f);
            }
            if(p.recalled&&!was.recalled) {
                const auto departed=spatial(v,was.feet);
                caption(v,"Recall",5,i==v.seat?local:departed,.483f,i!=v.seat);
                play(Boot+4,i==v.seat?local:departed,.483f,.56f);
                play(p.role==Role::Alien?Gill:Exhale+2,source,.319f,1.23f);
                tone(137,1.24f,.081f,146,source.pan);
                play(Grate+4,source,.262f,.62f);
            }
            if(was.escape && !p.escape)tone(445,.23f,.041f);
            if(was.pulse && !p.pulse && i==v.seat) {
                play(Gill,local,.226f,1.31f);
                chime(v,"Pulse ready");
            }
            const float delta=std::hypot(p.feet.x-was.feet.x,p.feet.z-was.feet.z);
            if(!p.active||delta>.92f || was.recalled!=p.recalled) {walked[i]=.38f;continue;}
            const float speed=std::hypot(p.velocity.x,p.velocity.z);
            // Match the two plants in gait.cpp. Keep fractional travel when
            // a snapshot covers several ticks so cadence cannot drift.
            if(p.grounded)walked[i]+=2*delta/strideMetres(speed);
            const bool landed=p.grounded && !was.grounded && was.velocity.y<-.8f;
            if(!p.grounded || (!landed && walked[i]<1.f))continue;
            walked[i]=landed?0.f:std::fmod(walked[i],1.f);
            const float weight=landed?1.33f:p.crouched?.151f:std::clamp(speed/6.18f,.479f,1.04f);
            auto atFeet=source;
            atFeet.origin=xyz(p.feet)+glm::vec3(0,.094f,0);
            // The seals soften wading. Landing, breathing, pulse and the
            // sound of nearby equipment keep their normal volume.
            const bool wrapped=p.pack.hushed()&&p.role==Role::Cyborg&&!landed&&!p.splashing;
            const float level=weight*(quietWading(m,p)&&!landed?.134f:wrapped?.37f:1.f);
            step(v,atFeet,p.role,p.feet,level,foot[i]++,i,p.splashing||landed,i==v.seat);
        }
        last=m;
    }
    void aimWater(Vec3 ear,float yaw) {
        const float rx=std::cos(yaw),rz=std::sin(yaw);
        // The four receiving pools radiate separately. The nearer pool
        // usually sets the direction, but the upper tiers carry over a ridge.
        float volume=0,bearing=0,brightness=0;
        for(const auto& drop:cascade::drops) {
            const float dx=drop.foot.x-ear.x,dz=drop.foot.z-ear.z;
            const float dy=drop.foot.y+.78f-ear.y;
            const float rr=dx*dx+dz*dz+dy*dy;
            if(rr>=14400.f)continue;
            const float range=std::sqrt(rr);
            const float weight=drop.half*std::clamp((120.f-range)/46.f,0.f,1.f)/(1.f+rr*.00157f);
            volume+=weight;
            bearing+=weight*(rx*dx+rz*dz)/std::max(range,drop.half);
            brightness+=weight/(1.f+rr*.00091f);
        }
        const float norm=1.f/std::max(.01f,volume);
        falls.aim(volume*.031f,.372f*bearing*norm,.13f+.83f*brightness*norm);

        // Find the nearest reach, including water round a bend. Blend all
        // nearby sections instead of flipping sides at a segment boundary.
        float presence=0,turn=0;
        const auto foot=cascade::drops.back().foot;
        if(ear.x>foot.x-19.f&&ear.x<61.f&&std::abs(ear.z-72.f)<34.f) {
            for(float x=std::max(foot.x,std::floor(ear.x*.5f)*2.f-18.f);x<=std::min(42.f,ear.x+18.f);x+=2.f) {
                const auto bed=Island::runoff(x);
                const float dx=x-ear.x,dz=bed.z-ear.z,dy=bed.level+.64f-ear.y;
                const float r=std::sqrt(dx*dx+dz*dz+dy*dy);
                const float distance=std::max(0.f,r-bed.half*.81f);
                const float weight=std::max(0.f,1.f-distance/14.f)/(1.f+distance*distance*.027f);
                presence+=weight;
                turn+=weight*(rx*dx+rz*dz)/std::max(r,bed.half);
            }
        }
        const float near=std::min(1.f,presence*.172f);
        creek.aim(.179f*near,.449f*turn/std::max(presence,.01f),.19f+.73f*near);
    }
public:
    explicit Mixer(const World& w):world(w){}
    Mixer(const World& w,const fs::path& root,bool speakers):Mixer(w) {load(root,speakers);}
    View::Cue soundCue(const View& v) const {
        // Follow the same fixed point as the spatial voice. Turning changes
        // the bearing. A silent source moving afterwards cannot be tracked.
        if(!cue.sound||!cueOrigin)return cue;
        const auto d=*cueOrigin-xyz(bodyOrigin(v.match.players[v.seat]));
        const auto range=std::hypot(d.x,d.z);
        if(range<.2f)return cue;
        const float c=std::cos(v.yaw),s=std::sin(v.yaw);
        const float right=d.x*c+d.z*s,front=d.x*s-d.z*c;
        auto result=cue;
        result.direction=right<-.54f*range?"Left":right>.54f*range?"Right":front<0?"Behind":"Ahead";
        return result;
    }
    void load(const fs::path& root,bool speakers) {
        if(!speakers)field.load(root/"ears.bin");
        rain=readClip(root/"rain.wav",2);
        shore=readClip(root/"shore.wav",2);
        clips[Sweep]=swipeSound();
        if(world.land) {
            falls.sound=readClip(root/"falls.wav",2);
            creek.sound=readClip(root/"creek.wav",2);
            clips[Rattle]=ratchetCall(true);
            clips[Clicks]=ratchetCall(false);
            clips[Rasp]=gloamRasp();
            for(int j=0;j<5;++j)clips[Bough+j]=wildSound(false,j);
        }
        int id=0;
        for(auto prefix:{"boots","metal","water","servo","splash"}) {
            for(int j=0;j<5 && id<Exhale;j++)
                clips[id++]=readClip(root/(std::string(prefix)+std::to_string(j)+".wav"),1);
        }
        for(auto name:{"exhale0","exhale1","exhale2","resonate","strain","gill"})
            clips[id++]=readClip(root/(std::string(name)+".wav"),1);
        if(world.land)for(int i=0;i<3;++i) {
            clips[Hurt+i]=hurtBreath(clips,false,i);
            clips[Hurt+3+i]=hurtBreath(clips,true,i);
        }
    }
    void mix(const View& v,bool audible,std::span<float> output,bool ambience=false) {
        if(!ambience)events(v);
        if(output.empty())return;
        const auto& me=v.match.players[v.seat];
        const auto& other=v.match.players[1-v.seat];
        if(field.ready()) {
            auto listener=xyz(bodyOrigin(me));
            listener.y+=me.crouched?eyeLow:eyeStanding;
            for(auto& q:voices)if(q.clip>=0 && q.direction.active)
                q.direction.aim(field,q.direction.origin-listener,v.yaw,v.pitch);
        }
        const bool warning=focusWarning(v.match,other)>0;
        const float showerGain=v.match.wild?.58f+.62f*rainfall(v.match):1.f;
        const float target=audible&&v.connected?1.88f*v.volume:0;
        const auto feet=ambience?Vec3{v.eye.x,v.eye.y-eyeStanding,v.eye.z}:me.feet;
        const bool deck=!v.match.wild||std::abs(feet.z+2.f)<23.f;
        const float canopy=v.match.wild?world.land->canopy(feet):0.f;
        const float covered=deck&&sheltered(feet)?1.f:.49f*canopy;
        const float water=v.match.wild?Island::waterAt(feet,v.match.water):v.match.water;
        const float depth=std::clamp((water-feet.y+.05f)*1.25f,0.f,1.f);
        const float apron=std::clamp((std::abs(feet.x-3.f)-8.f)*.107f,0.f,1.f);
        const float exposure=std::clamp(.052f+depth*.096f+apron*.109f-.009f*feet.y,.012f,.245f);
        const float windward=std::sin(v.yaw-.721f);
        if(v.match.wild)aimWater({feet.x,feet.y+(me.crouched?eyeLow:eyeStanding),feet.z},v.yaw);
        for(size_t frame=0;frame+1<output.size();frame+=2) {
            gain+=.003f*(target-gain);
            roof+=.00028f*(covered-roof);
            surf+=.00013f*(exposure-surf);
            wind+=.00029f*(windward-wind);
            track+=.002f*(std::max(me.focus,warning?other.focus:0.f)-track);
            pulseMix+=.0017f*((veiled(me)?1.f:0.f)-pulseMix);
            const float hz=warning?92+13*track:237+24*track;
            pitch+=tau*hz/rate;if(pitch>tau)pitch-=tau;
            breath+=tau*5.f/rate;if(breath>tau)breath-=tau;
            // The two players hear different signals. A tightening pattern
            // communicates progress while keeping the pitch near one note.
            lockRhythm+=(warning?2.02f+2.17f*track:3.86f+8.55f*track*track)/rate;
            if(lockRhythm>=1)lockRhythm-=1;
            const auto beat=[](float x) {
                return x<=0?0.f:std::min(x*35.f,1.f)*std::exp(-9.4f*x);
            };
            const float timing=warning?beat(lockRhythm)+.58f*beat(lockRhythm-.33f):beat(lockRhythm);
            const float toneShape=warning?.74f*std::sin(pitch)+.26f*std::sin(2*pitch+.14f):
               .51f*std::sin(pitch)+.33f*std::sin(2*pitch+.45f*std::sin(breath))+.16f*std::sin(4*pitch);
            const float tension=std::sqrt(track)*toneShape*(.027f+(warning?.182f:.133f)*timing);
            float stereo[2]{};
            for(auto& q:voices) {
                if(q.clip<0)continue;
                const auto& data=clips[q.clip];
                // Apply both ears to a single, already pitch-shifted sample.
                // The propagation time stays independent of the footstep pitch.
                if(q.direction.active) {
                    const auto point=q.direction.process(sample(data,q.age));
                    q.lpL+=q.filterL*(point.x-q.lpL);q.lpR+=q.filterR*(point.y-q.lpR);
                    stereo[0]+=q.lpL*q.gainL;stereo[1]+=q.lpR*q.gainR;
                    q.age+=q.speed;
                    if(q.age>=data.size()+(ears::history+32)*q.speed)q.clip=-1;
                    continue;
                }
                float l=sample(data,q.age-q.delayL),r=sample(data,q.age-q.delayR);
                if(q.pinna>.003f) {
                    l=std::lerp(l,sample(data,q.age-q.delayL-q.notch),q.pinna);
                    r=std::lerp(r,sample(data,q.age-q.delayR-q.notch),q.pinna);
                }
                q.lpL+=q.filterL*(l-q.lpL);q.lpR+=q.filterR*(r-q.lpR);
                stereo[0]+=q.lpL*q.gainL;stereo[1]+=q.lpR*q.gainR;
                q.age+=q.speed;
                if(q.age>data.size()+std::max(q.delayL,q.delayR)+q.notch+16.f)q.clip=-1;
            }
            for(auto& n:notes) {
                if(n.t>=n.length)continue;
                float t=n.t;n.t+=1.f/rate;
                float env=std::min(1.f,185*t)*std::exp(-4.1f*t/n.length);
                float tone=n.gain*env*std::sin(tau*t*(n.hz+n.bend*t));
                stereo[0]+=tone*(1-.63f*n.pan);stereo[1]+=tone*(1+.63f*n.pan);
            }
            gust+=tau*.059f/rate;if(gust>tau)gust-=tau;
            wash+=tau*.151f/rate;if(wash>tau)wash-=tau;
            const float shower=.262f+.032f*std::sin(gust)+.019f*std::sin(wash);
            float field[2]{},direct[2]{};
            for(int c=0;c<2;c++){
                float wet=rain[sampleIndex+c];
                rainLow[c]+=.12f*(wet-rainLow[c]);
                const float wave=shore[shoreIndex+c];
                surfLow[c]+=.083f*(wave-surfLow[c]);
                const float coast=std::lerp(surfLow[c],wave,.29f+.34f*depth);
                field[c]=std::lerp(wet,rainLow[c]*.64f,roof)*shower*showerGain*(1+(c?.081f:-.081f)*wind)
                    +coast*surf*(1-.51f*roof)*(1+(c?1.f:-1.f)*.14f*wind);
                if(v.match.wild)field[c]+=(falls.next(c)+creek.next(c))*(1-.37f*roof);
                // Cross-feed the delayed reflections. Exterior tails decay faster.
                auto at=[&](int n)->float {return delay[(head+delay.size()-n)%delay.size()][1-c];};
                const float echo=.6f*at(1919+241*c)+.45f*at(4561-151*c);
                delay[head][c]=stereo[c]+echo*(.12f+.25f*roof);
                direct[c]=stereo[c]+echo*(.065f+.26f*roof)+tension+rainLow[c]*pulseMix*.463f;
            }
            // Widen only the recorded sound field. Keep the mono sum and
            // timing of voices intact, especially when the listener turns.
            const float mid=.467f*(field[0]+field[1]),side=.714f*(field[0]-field[1]);
            const float left=(direct[0]+mid+side)*gain,right=(direct[1]+mid-side)*gain;
            // A linked soft knee preserves the bearing of a loud transient.
            const float peak=std::max(std::abs(left),std::abs(right));
            const float above=std::max(0.f,peak-.456f);
            const float scale=above>0.f?(.456f+above/(1.f+2.49f*above))/peak:1.f;
            output[frame]=left*scale;
            output[frame+1]=right*scale;
            head=(head+1)%delay.size();
            sampleIndex+=2;
            if(sampleIndex>=rain.size())sampleIndex=0;
            shoreIndex+=2;if(shoreIndex>=shore.size())shoreIndex=0;
        }
    }
};
#ifndef UNDERTOW_NO_WINDOW
namespace {
std::vector<SDL_AudioDeviceID> playbackDevices() {
    int count=0;
    auto* ids=SDL_GetAudioPlaybackDevices(&count);
    if(!ids)throw std::runtime_error(SDL_GetError());
    std::vector<SDL_AudioDeviceID> result(ids,ids+count);
    SDL_free(ids);
    return result;
}
}
void printAudioDevices() {
    if(!SDL_Init(SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
    auto devices=nlohmann::json::array();
    for(auto id:playbackDevices()) {
        auto* name=SDL_GetAudioDeviceName(id);
        devices.push_back({{"index",devices.size()},{"name",name?name:"Unknown output"}});
    }
    SDL_Quit();
    std::cout<<nlohmann::json{{"ok",true},{"devices",devices}}.dump(-1,' ',true)<<'\n';
}
Sound::Sound(const World& w,const fs::path& data,bool enabled,int deviceIndex,bool speakers):Sound(w) {
    if(!enabled)return;
    mixer->load(data/"audio",speakers);
    SDL_AudioSpec spec{SDL_AUDIO_F32,2,rate};
    if(SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        SDL_AudioDeviceID output=SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
        if(deviceIndex>=0) {
            const auto devices=playbackDevices();
            if(std::size_t(deviceIndex)>=devices.size())
                throw std::runtime_error("Unknown audio output. Check --audio-devices.");
            output=devices[deviceIndex];
        }
        stream=SDL_OpenAudioDeviceStream(output,&spec,nullptr,nullptr);
        if(stream&&!SDL_ResumeAudioStreamDevice(stream)) {
            SDL_DestroyAudioStream(stream);
            stream=nullptr;
        }
    }
    if(!stream) {
        if(deviceIndex>=0)throw std::runtime_error(std::string("Cannot open requested output. ")+SDL_GetError());
        std::cerr<<"No audio device, continuing silently. "<<SDL_GetError()<<'\n';
    }
}
#endif
Sound::Sound(const World& w):mixer(std::make_unique<Mixer>(w)) {}
Sound::~Sound() {
#ifndef UNDERTOW_NO_WINDOW
    if(stream)SDL_DestroyAudioStream(stream);
#endif
}
void Sound::update(View& v,bool inFocus,bool ambience) {
    // Keep observing even on silent devices so toggling captions mid-round
    // cannot replay every event that occurred since the last toggle.
    mixer->mix(v,inFocus,{},ambience);
    v.cue=mixer->soundCue(v);
#ifndef UNDERTOW_NO_WINDOW
    if(!stream)return;
    int bytes=SDL_GetAudioStreamQueued(stream);
    if(bytes<0)return;
    std::array<float,2*512> block{};
    while(bytes<3*int(sizeof(block))) {
        mixer->mix(v,inFocus,block,ambience);
        if(!SDL_PutAudioStreamData(stream,block.data(),sizeof(block)))break;
        bytes+=sizeof(block);
    }
#endif
}
void renderAudio(const World& w,const fs::path& data,const fs::path& replay,const fs::path& output,
                 int seat,int firstTick,bool speakers,std::span<const View> views) {
    if(fs::exists(output))throw std::runtime_error("Audio output already exists. Choose a new path.");
    Mixer mixer(w,data/"audio",speakers);
    std::array<float,2*rate/tickRate> tmp{};
    std::vector<int16_t> samples;
    std::size_t peak=0,clipped=0;
    auto append=[&] {
        if(samples.size()>=2*rate*240)throw std::runtime_error("Choose up to 240 seconds of game audio");
        for(float n:tmp) {
            const int value=int(std::lround(n*32767));
            peak=std::max(peak,std::size_t(std::abs(value)));
            if(std::abs(value)>32767)++clipped;
            samples.push_back(std::int16_t(std::clamp(value,-32767,32767)));
        }
    };
    if(!views.empty()) {
        // Six seconds per angle, matching the live waterfall preview.
        for(const auto& camera:views)for(int t=0;t<6*tickRate;++t) {
            mixer.mix(camera,true,tmp,true);
            append();
        }
    } else {
        std::ifstream input(replay);
        if(!input)throw std::runtime_error("Cannot read audio replay");
        View v{};v.seat=seat;v.connected=true;
        Session sim(w);
        sim.onTick=[&](const Match& m) {
            v.match=m;v.yaw=m.players[seat].yaw;v.pitch=m.players[seat].pitch;
            // Keep the filters and active sounds warm before a replay cut.
            mixer.mix(v,true,tmp);
            if(m.tick>firstTick)append();
        };
        sim.replay(input);
        if(samples.empty())throw std::runtime_error("No audio ticks after the requested start");
    }
    fs::create_directories(output.parent_path());
    std::ofstream dst(output,std::ios::binary);
    auto put=[&](std::uint32_t n,int bytes=4){dst.write(reinterpret_cast<const char*>(&n),bytes);};
    const auto size=std::uint32_t(samples.size()*sizeof(int16_t));
    dst.write("RIFF",4);put(size+36);dst.write("WAVEfmt ",8);put(16);put(1,2);put(2,2);
    put(rate);put(4*rate);put(4,2);put(16,2);dst.write("data",4);put(size);
    dst.write(reinterpret_cast<const char*>(samples.data()),size);
    dst.close();
    if(!dst)throw std::runtime_error("Could not save WAV");
    audioReport(samples,rate,clipped);
    std::cout<<"Stereo / seat "<<seat<<" / "<<samples.size()/2<<" frames / peak "<<peak<<"/32767\n";
}
} // namespace undertow
