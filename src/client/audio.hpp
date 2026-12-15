#pragma once
#include "view.hpp"
#include <memory>
#include <span>
#include <filesystem>

struct SDL_AudioStream;
namespace undertow {
class Mixer;
void printAudioDevices();
class Sound {
public:
    // An event-only listener uses the same attenuation and timing in replays.
    explicit Sound(const World&);
    Sound(const World&,const std::filesystem::path&,bool enabled,int deviceIndex=-1,bool speakers=false);
    ~Sound();
    Sound(const Sound&)=delete;
    Sound& operator=(const Sound&)=delete;
    void update(View& view,bool inFocus,bool ambience=false);
private:
    SDL_AudioStream* stream{};
    std::unique_ptr<Mixer> mixer;
};
void renderAudio(const World&,const std::filesystem::path& data,const std::filesystem::path& replay,
                 const std::filesystem::path& output,int seat,int firstTick,bool speakers,std::span<const View> views);
} // namespace undertow
