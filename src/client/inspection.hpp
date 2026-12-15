#pragma once
#include "renderer.hpp"
#include "undertow/network.hpp"
#include <vector>

namespace undertow {
struct Options {
    NetworkOptions network;
    std::filesystem::path map;
    std::filesystem::path capture,replay,listen,recording,gallery;
    std::vector<std::wstring> studies;
    std::vector<std::uint32_t> ticks;
    int fromTick{},studyTime{-1},pad{-2},audioDevice{-1};
    bool listDevices{},speakers{},island{},setup{},localDuel{};
    std::wstring shot,side,camera=L"first";
    int width=1440,height=810,fps=120,frames{},seat{};
    bool offscreen{},motion{},probe{},metrics{},temporal=true,vsync=true,hidden{},join{},hud{},captions{},silent{},pilot{},stats{},help{};
    Options(int,std::filesystem::path::value_type**,const std::filesystem::path& bin);
};

// Both kinds of capture use the same camera, replay poses, timing and cuts.
class Inspection {
    const Options& opt;
    const World& world;
    const std::array<BindPose,2> rigs;
    std::vector<View> timeline;
    bool cut(int frame) const {
        return frame==0 || frame*timeline.size()/opt.frames!=(frame-1)*timeline.size()/opt.frames;
    }
public:
    Inspection(const Options&,const World&,const std::array<BindPose,2>&,View&);
    void begin(View&,int frame) const;
    void prepare(View&,int frame,std::filesystem::path& screenshot) const;
    void report(Telemetry&,const View&) const;
};
int inspectOffscreen(const Options&,const World&);
} // namespace undertow
