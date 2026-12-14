#include "audio.hpp"
#include "telemetry.hpp"
#include "undertow/session.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <span>
#include <vector>

namespace undertow {
namespace {
namespace fs=std::filesystem;
constexpr int rate=48000;
constexpr float tau=6.28318531f;
using Samples=std::vector<float>;
enum Clip {Boot,Grate=5,Water=10,Servo=15,Splash=20,ClipCount=22};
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
struct Voice {
    int clip{-1};
    float age{},speed{1},gainL{},gainR{},delayL{},delayR{},lpL{},lpR{},filterL{},filterR{};
};
struct Tone {float hz{},length{},t{},gain{},bend{},pan{};};
struct Place {float pan{},gain{},rear{},height{};bool blocked{};};
float sample(const Samples& data,float at) {
    if(at<0.f || at>=float(data.size()-1))return 0.f;
    const auto i=static_cast<std::size_t>(at);
    return std::lerp(data[i],data[i+1],at-float(i));
}
bool sheltered(Vec3 p) {
    return (p.x>-11 && p.x<15 && std::abs(p.z+2)<4.2f && p.y<3.1f) ||
           (std::abs(p.x-.5f)<8.f && std::abs(p.z+2)>18.f && p.y<4.5f);
}
}

class Mixer {
    const World& world;
    Samples rain;
    std::array<Samples,ClipCount> clips;
    std::array<Voice,36> voices{};
    std::array<Tone,20> notes{};
    std::array<std::array<float,2>,5189> delay{};
    std::array<float,2> walked{},rainLow{};
    float roof{},gain{},track{},pitch{},pulseMix{},breath{};
    std::uint32_t head{},index{},effect{},foot[2]{},sampleIndex{};
    Match last{};
    bool started{};
    Place local{0,1};
    void tone(float hz,float seconds,float volume,float chirp=0,float pan=0) {
        notes[effect++%notes.size()]={hz,seconds,0,volume,chirp,pan};
    }
    Place locate(const View& v,int seat) const {
        if(seat==v.seat)return local;
        return spatial(v,bodyOrigin(v.match.players[seat]));
    }
    Place spatial(const View& v,Vec3 b) const {
        auto a=bodyOrigin(v.match.players[v.seat]);
        const auto d=xyz(b)-xyz(a);
        const float dist=std::max(.1f,glm::length(d));
        const float right=(d.x*std::cos(v.yaw)+d.z*std::sin(v.yaw))/dist;
        const float front=(d.x*std::sin(v.yaw)-d.z*std::cos(v.yaw))/dist;
        a.y+=v.match.players[v.seat].crouched?eyeLow:eyeStanding;
        b.y+=.32f;
        const bool blocked=!lineOfSight(world,v.match,a,b);
        const float falloff=std::max(0.f,1.f-dist/26.f)/(1.f+.078f*dist);
        return {std::clamp(right,-1.f,1.f),falloff*(blocked?.37f:1.f),
                std::max(0.f,-front),d.y/dist,blocked};
    }
    void play(int clip,Place p,float level,float speed=1.f) {
        if(p.gain<.002f)return;
        auto& q=voices[index++%voices.size()];
        q={};q.clip=clip;q.speed=speed;
        // Head shadow, arrival time disparity and a darker rear hemisphere.
        const float g=level*p.gain;
        q.gainL=g*std::sqrt(1-.73f*p.pan);
        q.gainR=g*std::sqrt(1+.73f*p.pan);
        q.delayL=std::max(0.f,29*p.pan);q.delayR=std::max(0.f,-29*p.pan);
        const float cut=p.blocked?.114f:std::clamp(.89f-.58f*p.rear+.18f*p.height,.22f,.98f);
        q.filterL=cut*(1-.62f*std::max(0.f,p.pan));
        q.filterR=cut*(1+.62f*std::min(0.f,p.pan));
    }
    void events(const View& v) {
        const auto& m=v.match;
        const auto& me=m.players[v.seat];
        if(!started || m.round!=last.round || m.tick<last.tick) {
            walked={};foot[0]=foot[1]=0;
            last=m;started=v.connected;
            return;
        }
        if(m.phase!=last.phase) {
            if(m.phase==Phase::Hunt) {
                tone(103,2.1f,.154f,-1.2f);tone(156,1.93f,.104f,1);
                tone(301,.78f,.054f);play(Grate+2,local,.15f,.67f);
            }
            if(m.phase==Phase::Result) {
                tone(m.winner==v.seat?392.f:147.f,1.4f,.12f);
                tone(m.winner==v.seat?587.f:111.f,1.91f,.072f);
            }
        }
        if(beaconActive(m)&&!beaconActive(last)){
            const auto at=spatial(v,world.beacon);
            // Partials of the station bell. Keep its tail in the lane
            // above the listener even when a ceiling muffles its attack.
            for(float f:{216.f,321.f,488.f,750.f,964.f})
                tone(f,2.44f,21.f/f,0,at.pan*.74f);
            play(Grate+2,at,.49f,.59f);
        }
        if(beaconActive(m)&&m.control[v.seat]&&!last.control[v.seat])
            tone(541,.25f,.062f);
        if(m.phase==Phase::Prepare && m.remaining<=180 && (m.remaining+59)/60!=(last.remaining+59)/60)
            tone(528,.21f,.095f);
        if(!last.players[v.seat].carrying && me.carrying) {
            tone(764,.23f,.072f,350);tone(1154,.31f,.041f,17);play(Servo+4,local,.23f,1.26f);
        }
        for(int i=0;i<2;++i) if(m.phase==Phase::Prepare && m.players[i].ready&&!last.players[i].ready) {
            tone(i==v.seat?542.f:723.f,.18f,.071f,50);
        }
        if(m.players[1-v.seat].focus>0 && last.players[1-v.seat].focus==0) {
            tone(265,.23f,.079f,114);tone(530,.15f,.026f);
        }
        for(int i=0;i<2;i++) {
            const auto& p=m.players[i];const auto& was=last.players[i];
            const auto source=locate(v,i);
            if(p.carrying&&!was.carrying) {
                play(Servo+3,source,.39f,hasLure(p)?1.31f:.87f);
                play(Grate,source,.18f,.83f);
            }
            if(p.vault && !was.vault)play(Grate+2,source,.216f,.79f);
            if(was.vault>vaultTicks/3 && p.vault<=vaultTicks/3 && p.vault)
                play(Boot+1,source,.431f,.85f);
            if(sidestepping(p)&&!sidestepping(was))play(Servo+1,source,.343f,1.163f);
            if(p.lure && !was.lure)play(Servo+4,source,.27f,1.46f);
            const auto beat=lureBeat(p);
            if(m.phase==Phase::Hunt && beat>=0 && beat!=lureBeat(was)) {
                const auto f=spatial(v,p.lureOrigin);
                const auto sound=p.lureOrigin.y<m.water?Water:Boot;
                play(sound+(beat*3+1)%5,f,.49f,p.role==Role::Cyborg?.986f:.78f);
                if(sound==Water)play(Splash+(beat&1),f,.164f,.92f);
            }
            if(p.deployed&&!was.deployed) {
                play(Grate+1,source,.43f,.66f);play(Servo+2,source,.26f,.52f);
                tone(98,.44f,.139f*source.gain,-60,source.pan);
            }
            if(veiled(p)&&!veiled(was)) {
                tone(119,.94f,.13f*source.gain,94,source.pan);
                tone(371,.66f,.059f*source.gain,-244,source.pan);
                play(Splash,source,.16f,1.33f);
            }
            if(p.recalled&&!was.recalled) {
                tone(183,1.04f,.138f,202);tone(368,.91f,.064f,238);
                play(Grate+4,local,.22f,.62f);
            }
            if(was.escape && !p.escape)tone(605,.26f,.054f);
            if(was.pulse && !p.pulse && i==v.seat)tone(412,.32f,.063f,62);
            const float delta=std::hypot(p.feet.x-was.feet.x,p.feet.z-was.feet.z);
            if(!p.active||delta>.92f) {walked[i]=0;continue;}
            if(p.grounded)walked[i]+=delta;
            const bool landed=p.grounded && !was.grounded && was.velocity.y<-.8f;
            const float speed=std::hypot(p.velocity.x,p.velocity.z);
            if(!p.grounded || (!landed && walked[i]<(p.crouched?.96f:1.48f)))continue;
            walked[i]=0;
            const int variant=(foot[i]++*3+i*2)%5;
            const float weight=landed?1.46f:p.crouched?.19f:std::clamp(speed/5.7f,.57f,1.1f);
            const float pitch=(p.role==Role::Alien?.79f:1.02f)+.016f*(variant-2);
            if(p.feet.y<m.water) {
                play(Water+variant,source,.49f*weight,pitch);
                if(p.splashing || landed)play(Splash+(variant%2),source,.21f*weight,.88f+.04f*variant);
            } else {
                const bool metal=p.feet.y>.03f && p.feet.y<3.59f && p.feet.x>-.2f && p.feet.x<3.8f;
                play((metal?Grate:Boot)+variant,source,.49f*weight,pitch);
                if(p.role==Role::Cyborg)play(Servo+variant,source,.147f*weight,pitch*.85f);
                else play(Boot+(variant+2)%5,source,.14f*weight,pitch*.62f);
            }
        }
        last=m;
    }
public:
    Mixer(const World& w,const fs::path& root):world(w),rain(readClip(root/"rain.wav",2)){
        int id=0;
        for(auto prefix:{"boots","metal","water","servo","splash"}) {
            for(int j=0;j<5 && id<ClipCount;j++)
                clips[id++]=readClip(root/(std::string(prefix)+std::to_string(j)+".wav"),1);
        }
    }
    void mix(const View& v,bool audible,std::span<float> output) {
        events(v);
        const auto& me=v.match.players[v.seat];
        const auto& other=v.match.players[1-v.seat];
        const bool warning=other.focus>0;
        const float target=audible&&v.connected?1.47f*v.volume:0;
        const float covered=sheltered(me.feet)?1.f:0.f;
        for(size_t frame=0;frame+1<output.size();frame+=2) {
            gain+=.003f*(target-gain);
            roof+=.00028f*(covered-roof);
            track+=.002f*(std::max(me.focus,other.focus)-track);
            pulseMix+=.0017f*((veiled(me)?1.f:0.f)-pulseMix);
            const float hz=warning?388+209*track:195+304*track;
            pitch+=tau*hz/rate;if(pitch>tau)pitch-=tau;
            breath+=tau*5.f/rate;if(breath>tau)breath-=tau;
            const float toneShape=.73f*std::sin(pitch)+.17f*std::sin(2*pitch+.4f*std::sin(breath))
                                 +.10f*std::sin(3*pitch+.16f);
            const float tension=.094f*toneShape*std::sqrt(track)*(warning?(.7f+.3f*std::sin(breath)):1.f);
            float stereo[2]{};
            for(auto& q:voices) {
                if(q.clip<0)continue;
                const auto& data=clips[q.clip];
                float l=sample(data,q.age-q.delayL),r=sample(data,q.age-q.delayR);
                q.lpL+=q.filterL*(l-q.lpL);q.lpR+=q.filterR*(r-q.lpR);
                stereo[0]+=q.lpL*q.gainL;stereo[1]+=q.lpR*q.gainR;
                q.age+=q.speed;
                if(q.age>data.size()+32)q.clip=-1;
            }
            for(auto& n:notes) {
                if(n.t>=n.length)continue;
                float t=n.t;n.t+=1.f/rate;
                float env=std::min(1.f,185*t)*std::exp(-4.1f*t/n.length);
                float tone=n.gain*env*std::sin(tau*t*(n.hz+n.bend*t));
                stereo[0]+=tone*(1-.63f*n.pan);stereo[1]+=tone*(1+.63f*n.pan);
            }
            for(int c=0;c<2;c++){
                float wet=rain[sampleIndex+c];
                rainLow[c]+=.12f*(wet-rainLow[c]);
                const float ambience=std::lerp(wet,rainLow[c]*.67f,roof)*.495f;
                // Cross-feed the delayed reflections. Exterior tails decay faster.
                auto at=[&](int n)->float {return delay[(head+delay.size()-n)%delay.size()][1-c];};
                const float echo=.6f*at(1919+241*c)+.45f*at(4561-151*c);
                delay[head][c]=stereo[c]+echo*(.12f+.25f*roof);
                const float signal=(stereo[c]+echo*(.065f+.26f*roof)+ambience+tension+
                                   rainLow[c]*pulseMix*.92f)*gain;
                output[frame+c]=signal/(1+.36f*std::abs(signal));
            }
            head=(head+1)%delay.size();
            sampleIndex+=2;
            if(sampleIndex>=rain.size())sampleIndex=0;
        }
    }
};
Sound::Sound(const World& w,const fs::path& data,bool enabled) {
    if(!enabled)return;
    mixer=std::make_unique<Mixer>(w,data/"audio");
    SDL_AudioSpec spec{SDL_AUDIO_F32,2,rate};
    if(SDL_InitSubSystem(SDL_INIT_AUDIO))
        stream=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,nullptr,nullptr);
    if(stream) SDL_ResumeAudioStreamDevice(stream);
    else std::cerr<<"No audio device, continuing silently. "<<SDL_GetError()<<'\n';
}
Sound::~Sound() { if(stream)SDL_DestroyAudioStream(stream); }
void Sound::update(const View& v,bool inFocus) {
    if(!stream)return;
    int bytes=SDL_GetAudioStreamQueued(stream);
    if(bytes<0)return;
    std::array<float,2*512> block{};
    mixer->mix(v,inFocus,{});
    while(bytes<3*int(sizeof(block))) {
        mixer->mix(v,inFocus,block);
        if(!SDL_PutAudioStreamData(stream,block.data(),sizeof(block)))break;
        bytes+=sizeof(block);
    }
}
void renderAudio(const World& w,const fs::path& data,const fs::path& replay,const fs::path& output,
                 int seat,int firstTick) {
    if(fs::exists(output))throw std::runtime_error("Audio output already exists. Choose a new path.");
    std::ifstream input(replay);
    if(!input)throw std::runtime_error("Cannot read audio replay");
    Mixer mixer(w,data/"audio");
    Session sim(w);
    std::array<float,2*rate/tickRate> tmp{};
    View v{};v.seat=seat;v.connected=true;
    std::vector<int16_t> samples;
    std::size_t peak=0,clipped=0;
    sim.onTick=[&](const Match& m) {
        if(m.tick<=firstTick)return;
        if(samples.size()>=2*rate*240)throw std::runtime_error("Choose up to 240 seconds of game audio");
        v.match=m;v.yaw=m.players[seat].yaw;
        mixer.mix(v,true,tmp);
        for(float n:tmp) {
            const int value=int(std::lround(n*32767));
            peak=std::max(peak,std::size_t(std::abs(value)));
            if(std::abs(value)>32767)++clipped;
            samples.push_back(std::int16_t(std::clamp(value,-32767,32767)));
        }
    };
    sim.replay(input);
    if(samples.empty())throw std::runtime_error("No audio ticks after the requested start");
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
