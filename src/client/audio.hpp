#pragma once
#include "view.hpp"
#include <array>
#include <cstdint>

struct SDL_AudioStream;
namespace undertow {
// A short stereo stream keeps interactive cues local and responsive.
class Sound {
public:
    explicit Sound(bool enabled);
    ~Sound();
    Sound(const Sound&)=delete;
    Sound& operator=(const Sound&)=delete;
    void update(const View& view, bool inFocus);
private:
    SDL_AudioStream* stream{};
    std::uint32_t random{4421};
    float noise();
    struct Cue { float pitch{},tail{},age{100},pan{},gain{},chirp{},rough{}; };
    std::array<Cue,16> notes{};
    std::size_t next{};
    void ring(float hz,float length,float gain,float pan=0,float chirp=0,float rough=0);
    std::array<float,2> walking{},low{},mid{},wind{};
    float volume{},phase{},gust{},focus{};
    Match previous{};
    bool started{};
};
} // namespace undertow
