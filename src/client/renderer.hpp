#pragma once
#include "undertow/content.hpp"
#include "view.hpp"
#include <memory>

struct SDL_Window;
namespace undertow {
struct Telemetry;
class Renderer {
public:
    Renderer(SDL_Window*, const std::filesystem::path& data, const Scene&,const World&,bool vsync,Telemetry* report=nullptr,
             int offscreenWidth=0,int offscreenHeight=0);
    ~Renderer();
    Renderer(const Renderer&)=delete;
    Renderer& operator=(const Renderer&)=delete;
    void resize();
    void finishCaptures();
    bool present(const View&,const std::filesystem::path& capture={});
    std::string deviceName() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace undertow
