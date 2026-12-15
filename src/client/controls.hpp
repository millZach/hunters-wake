#pragma once
#include "view.hpp"
#include <SDL3/SDL.h>
#include <array>
#include <filesystem>

namespace undertow {
struct PadInput {
    Input cmd{};
    float lookX{},lookY{};
    bool guide{},senses{},accept{},tab{},secondary{},kit{};
    int row{},adjust{};
    bool active() const {
        return cmd.buttons || cmd.forward!=0 || cmd.strafe!=0 || lookX!=0 || lookY!=0 ||
               guide || senses || accept || tab || secondary || kit || row || adjust;
    }
};
class Controller {
    int index{-1};
    SDL_Gamepad* pad{};
    std::uint32_t previous{};
    std::uint64_t reconnect{};
    bool triggerDown{},secondaryDown{};
public:
    explicit Controller(int controller);
    ~Controller();
    Controller(const Controller&)=delete;
    bool connected() const {return pad && SDL_GamepadConnected(pad);}
    bool triggerPress(const SDL_GamepadAxisEvent&,bool secondary=false);
    PadInput read(float seconds,bool menu);
};
class Settings {
    std::filesystem::path path;
    std::array<SDL_Scancode,10> keys{};
    void updateNames(View&);
    void save(View&) const;
public:
    explicit Settings(View&,const std::filesystem::path& preferences={});
    void toggle(View& v);
    void option(View&,int row,int amount,bool accept);
    bool press(View&,SDL_Scancode,Input&);
    void held(const bool* down,Input&) const;
};
} // namespace undertow
