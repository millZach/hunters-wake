#include "audio.hpp"
#include <SDL3/SDL.h>
#include <cmath>
#include <algorithm>
#include <iostream>

namespace undertow {
Sound::Sound(bool enabled) {
    if(!enabled)return;
    SDL_AudioSpec spec{SDL_AUDIO_F32,2,48000};
    if(SDL_InitSubSystem(SDL_INIT_AUDIO))
        stream=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,nullptr,nullptr);
    if(stream) SDL_ResumeAudioStreamDevice(stream);
    else std::cerr<<"No audio device, continuing silently. "<<SDL_GetError()<<'\n';
}
Sound::~Sound() { if(stream)SDL_DestroyAudioStream(stream); }
float Sound::noise() {
    random^=random<<13;random^=random>>17;random^=random<<5;
    return static_cast<float>(random>>8)*(1.f/8388608)-1.f;
}
void Sound::ring(float hz,float length,float gain,float pan,float chirp,float rough) {
    notes[next++%notes.size()]={hz,length,0.f,pan,gain,chirp,rough};
}
void Sound::update(const View& v,bool inFocus) {
    if(!stream)return;
    const auto& m=v.match;const auto& me=m.players[v.seat];
    const auto& was=previous.players[v.seat];
    if(started && m.round==previous.round) {
        if(m.phase!=previous.phase && m.phase==Phase::Hunt) {
            ring(111,2.5f,.118f,0,-1.2f);ring(164,2.2f,.07f,0,1.4f);
            ring(325,.89f,.041f);
        }
        if(m.phase!=previous.phase && m.phase==Phase::Result) {
            ring(m.winner==v.seat?440.f:165.f,1.4f,.11f);
            ring(m.winner==v.seat?660.f:131.f,2.1f,.07f);
        }
        if(!was.carrying&&me.carrying) {
            ring(760,.22f,.095f,-.1f,346);
            ring(1132,.32f,.045f,.2f,32);
        }
        if(!was.deployed&&me.deployed) {
            ring(85,.56f,.19f,0,-62,.39f);ring(622,.24f,.057f,0,-48,.34f);
        }
        if(m.phase==Phase::Prepare&&m.remaining<=180 && (m.remaining+59)/60!=(previous.remaining+59)/60)
            ring(546,.14f,.058f);
        for(int i=0;i<2;i++){
            auto& p=m.players[i];
            auto pos=xyz(p.feet),prev=xyz(previous.players[i].feet);
            const float walked=glm::length(glm::vec2(pos.x-prev.x,pos.z-prev.z));
            if(walked>.8f)continue;
            walking[i]+=walked;
            if(p.grounded&&walking[i]>(p.crouched?1.32f:1.65f)) {
                walking[i]=0;
                auto d=pos-xyz(me.feet);
                auto dist=glm::length(d);
                float pan=(d.x*std::cos(v.yaw)+d.z*std::sin(v.yaw))/std::max(.1f,dist);
                float gain=(p.crouched?.022f:.111f)/(1+dist*.33f);
                const bool wet=p.feet.y<m.water;
                if(wet){
                    ring(313+noise()*54,.22f,gain*1.23f,pan,-500,.91f);
                    if(p.splashing)ring(775,.4f,gain,pan,-346,.88f);
                } else {
                    ring(97+noise()*17,.133f,gain,pan,-114,.42f);
                    if(pos.y>.14f)ring(459,.206f,gain*.37f,pan,-14,.13f);
                }
            }
        }
    }
    started=v.connected; previous=m;
    int bytes=SDL_GetAudioStreamQueued(stream);
    if(bytes<0) return;
    constexpr int frames=512;
    constexpr float step=1.f/48000.f, tau=6.2831853f;
    float block[frames*2];
    const bool sheltered=(std::abs(v.eye.z+2)<4 && v.eye.y<3.1f && v.eye.x>-11 && v.eye.x<15);
    const float target=inFocus&&v.connected?.68f:0.f;
    while(bytes<6*frames*int(sizeof(float))*2) {
        for(int i=0;i<frames;i++){
            volume+=.002f*(target-volume);
            gust+=step*.91f;if(gust>tau) gust-=tau;
            focus+=.001f*(me.focus-focus);
            phase+=step*tau*(220+375*focus);if(phase>tau)phase-=tau;
            float stereo[2]{};
            for(int j=0;j<2;j++){
                float a=noise();
                wind[j]+=.006f*(a-wind[j]);
                low[j]+=.063f*(a-low[j]);
                mid[j]+=.51f*(a-mid[j]);
                stereo[j]=wind[j]*(.50f+.21f*std::sin(gust))+low[j]*.054f+
                          (mid[j]-low[j])*(sheltered?.009f:.028f)+focus*.087f*std::sin(phase);
            }
            for(auto& note:notes){
                if(note.age>=note.tail)continue;
                float t=note.age;note.age+=step;
                float env=std::min(1.f,t*165)*std::exp(-5*t/note.tail);
                float signal=std::sin(tau*t*(note.pitch+note.chirp*t));
                float a=env*note.gain*std::lerp(signal,noise(),note.rough);
                stereo[0]+=a*(1-.66f*note.pan);stereo[1]+=a*(1+.66f*note.pan);
            }
            for(int c=0;c<2;c++)block[i*2+c]=std::clamp(stereo[c]*volume,-.87f,.87f);
        }
        if(!SDL_PutAudioStreamData(stream,block,sizeof block)) break;
        bytes+=sizeof block;
    }
}
} // namespace undertow
