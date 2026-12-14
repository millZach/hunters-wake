#pragma once
#include "view.hpp"
#include <memory>
#include <filesystem>

struct SDL_AudioStream;
namespace undertow {
class Mixer;
class Sound {
public:
    Sound(const World&,const std::filesystem::path&,bool enabled);
    ~Sound();
    Sound(const Sound&)=delete;
    Sound& operator=(const Sound&)=delete;
    void update(const View& view,bool inFocus);
private:
    SDL_AudioStream* stream{};
    std::unique_ptr<Mixer> mixer;
};
void renderAudio(const World&,const std::filesystem::path& data,const std::filesystem::path& replay,
                 const std::filesystem::path& output,int seat,int firstTick);
} // namespace undertow
