#include "controls.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <memory>
#include <set>

namespace undertow {
namespace {
constexpr int triggerThreshold=7300;
constexpr std::array defaults{SDL_SCANCODE_W,SDL_SCANCODE_S,SDL_SCANCODE_A,SDL_SCANCODE_D,
    SDL_SCANCODE_LSHIFT,SDL_SCANCODE_LCTRL,SDL_SCANCODE_SPACE,SDL_SCANCODE_E,SDL_SCANCODE_Q,SDL_SCANCODE_H};
bool allowed(SDL_Scancode k) {
    return k>0 && k<SDL_SCANCODE_COUNT && k!=SDL_SCANCODE_ESCAPE && k!=SDL_SCANCODE_RETURN &&
        k!=SDL_SCANCODE_TAB && k!=SDL_SCANCODE_F1 && k!=SDL_SCANCODE_F3 && k!=SDL_SCANCODE_F11 &&
        k!=SDL_SCANCODE_F12 && SDL_GetScancodeName(k)[0];
}
glm::vec2 stick(SDL_Gamepad* pad,SDL_GamepadAxis axis,float deadzone) {
    glm::vec2 raw{float(SDL_GetGamepadAxis(pad,axis)),float(SDL_GetGamepadAxis(pad,SDL_GamepadAxis(axis+1)))};
    const auto length=glm::length(raw)/32767.f;
    if(length<=deadzone)return {};
    const float amount=(std::min(1.f,length)-deadzone)/(1-deadzone);
    return glm::normalize(raw)*amount;
}
}
Controller::Controller(int controller):index(controller) {
    if(index>=0 && !SDL_InitSubSystem(SDL_INIT_GAMEPAD))index=-1;
}
Controller::~Controller() { if(pad) SDL_CloseGamepad(pad); }
bool Controller::triggerPress(const SDL_GamepadAxisEvent& axis,bool secondary) {
    const auto target=secondary?SDL_GAMEPAD_AXIS_LEFT_TRIGGER:SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
    if(!pad || axis.axis!=target || axis.which!=SDL_GetGamepadID(pad))return false;
    bool& held=secondary?secondaryDown:triggerDown;
    const bool down=axis.value>triggerThreshold;
    const bool rise=down&&!held;
    held=down;
    return rise;
}
PadInput Controller::read(float seconds,bool menu) {
    PadInput input{};
    if(index<0)return input;
    const auto now=SDL_GetTicks();
    if(!connected()){
        if(pad){SDL_CloseGamepad(pad);pad=nullptr;previous=0;triggerDown=secondaryDown=false;}
        if(now<reconnect)return input;
        reconnect=now+800;
        int count=0;
        auto devices=SDL_GetGamepads(&count);
        if(devices && index<count)pad=SDL_OpenGamepad(devices[index]);
        SDL_free(devices);
        if(!pad)return input;
    }
    std::uint32_t buttons=0;
    for(int i=0;i<=SDL_GAMEPAD_BUTTON_DPAD_RIGHT;++i)
        if(SDL_GetGamepadButton(pad,SDL_GamepadButton(i)))buttons|=1u<<i;
    auto pressed=[&](int n){return (buttons&~previous)&(1u<<n);};
    auto down=[&](int n){return buttons&(1u<<n);};
    input.guide=pressed(SDL_GAMEPAD_BUTTON_START);
    input.kit=pressed(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
    input.senses=pressed(SDL_GAMEPAD_BUTTON_BACK);
    triggerDown=SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)>triggerThreshold;
    secondaryDown=SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_LEFT_TRIGGER)>triggerThreshold;
    if(menu) {
        input.accept=pressed(SDL_GAMEPAD_BUTTON_SOUTH);
        input.tab=pressed(SDL_GAMEPAD_BUTTON_NORTH);
        input.row=bool(pressed(SDL_GAMEPAD_BUTTON_DPAD_DOWN))-bool(pressed(SDL_GAMEPAD_BUTTON_DPAD_UP));
        input.adjust=bool(pressed(SDL_GAMEPAD_BUTTON_DPAD_RIGHT))-bool(pressed(SDL_GAMEPAD_BUTTON_DPAD_LEFT));
        if(pressed(SDL_GAMEPAD_BUTTON_EAST))input.guide=true;
    } else {
        auto move=stick(pad,SDL_GAMEPAD_AXIS_LEFTX,.16f);
        auto look=stick(pad,SDL_GAMEPAD_AXIS_RIGHTX,.13f);
        input.cmd.forward=-move.y;input.cmd.strafe=move.x;
        const float velocity=(.23f+.77f*glm::length(look))*std::clamp(seconds,0.f,.05f);
        input.lookX=look.x*velocity*1900.f;
        input.lookY=look.y*velocity*1190.f;
        if(down(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)||down(SDL_GAMEPAD_BUTTON_LEFT_STICK))input.cmd.buttons|=Sprint;
        if(down(SDL_GAMEPAD_BUTTON_EAST))input.cmd.buttons|=Crouch;
        if(triggerDown)input.cmd.buttons|=Focus;
        input.secondary=secondaryDown;
        if(pressed(SDL_GAMEPAD_BUTTON_WEST))input.cmd.buttons|=Interact;
        if(pressed(SDL_GAMEPAD_BUTTON_NORTH))input.cmd.buttons|=Shelter;
        if(pressed(SDL_GAMEPAD_BUTTON_SOUTH))input.cmd.buttons|=Jump;
        if(pressed(SDL_GAMEPAD_BUTTON_DPAD_UP))input.cmd.buttons|=Ready;
    }
    previous=buttons;
    return input;
}

Settings::Settings(View& v,const std::filesystem::path& file):path(file),keys(defaults) {
    std::ifstream f(path);
    std::string tag;float look{},field{},vol{},size{};bool inverse{},clear{};
    if(f>>tag>>look>>field>>vol>>size>>inverse>>clear && tag=="UW1" &&
       look>=.2f&&look<=4 &&field>=55&&field<=100 &&vol>=0&&vol<=1 &&size>=.85f&&size<=1.8f) {
        v.sensitivity=look;v.fov=field;v.volume=vol;v.hudScale=size;v.invert=inverse;v.contrast=clear;
        auto candidate=defaults;
        std::set<int> assigned;
        for(auto& code:candidate) {
            int k{};
            if(!(f>>k) || !allowed(SDL_Scancode(k)) || !assigned.insert(k).second)break;
            code=SDL_Scancode(k);
        }
        if(assigned.size()==candidate.size()) {
            keys=candidate;
            // Older UW1 files end after the key list.
            bool captions{};
            if(f>>captions)v.captions=captions;
        }
    }
    updateNames(v);
}
void Settings::updateNames(View& v) {
    for(int i=0;i<keys.size();++i)v.keys[i]=SDL_GetScancodeName(keys[i]);
}
void Settings::save(View& v) const {
    if(path.empty())return;
    auto tmp=path;tmp+=".tmp";
    std::ofstream f(tmp);
    f<<"UW1 "<<v.sensitivity<<' '<<v.fov<<' '<<v.volume<<' '<<v.hudScale<<' '<<v.invert<<' '<<v.contrast;
    for(const auto k:keys)f<<' '<<int(k);
    f<<' '<<v.captions<<'\n';f.close();
    std::error_code ec;
    if(f)std::filesystem::rename(tmp,path,ec);
    v.settingsFailed=!f||bool(ec);
}
void Settings::toggle(View& v) {
    v.help=!v.help;v.options=false;v.binding=false;
}
void Settings::option(View& v,int row,int amount,bool accept) {
    if(!v.options || v.binding)return;
    v.option=(v.option+row+9)%9;
    if(!amount&&!accept)return;
    const float step=float(amount);
    auto bounded=[](float x,float a,float b){return std::round(std::clamp(x,a,b)*100.f)*.01f;};
    switch(v.option){
        case 0:v.sensitivity=bounded(v.sensitivity+step*.1f,.2f,4.f);break;
        case 1:v.fov=bounded(v.fov+step,55.f,100.f);break;
        case 2:v.volume=bounded(v.volume+step*.05f,0.f,1.f);break;
        case 3:v.hudScale=bounded(v.hudScale+step*.05f,.85f,1.8f);break;
        case 4:v.contrast=!v.contrast;break;
        case 5:v.invert=!v.invert;break;
        case 6:
            if(!accept)v.rebind=(v.rebind+amount+10)%10;
            else v.binding=true;
            return;
        case 7:v.captions=!v.captions;break;
        case 8:
            if(!accept)return;
            v.sensitivity=1;v.hudScale=1;v.volume=.92f;v.fov=71;
            v.invert=false;v.contrast=false;v.captions=false;keys=defaults;updateNames(v);
            break;
    }
    save(v);
}
bool Settings::press(View& v,SDL_Scancode key,Input& input) {
    if(v.binding){
        if(key==SDL_SCANCODE_ESCAPE){v.binding=false;return true;}
        if(!allowed(key))return true;
        auto taken=std::find(keys.begin(),keys.end(),key);
        if(taken!=keys.end())std::swap(*taken,keys[v.rebind]);
        else keys[v.rebind]=key;
        updateNames(v);save(v);v.binding=false;
        return true;
    }
    if(key==SDL_SCANCODE_F1){toggle(v);return true;}
    if(v.help) {
        if(key==SDL_SCANCODE_TAB){v.options=!v.options;return true;}
        if(key==SDL_SCANCODE_ESCAPE){toggle(v);return true;}
        if(v.options)option(v,(key==SDL_SCANCODE_DOWN)-(key==SDL_SCANCODE_UP),
            (key==SDL_SCANCODE_RIGHT)-(key==SDL_SCANCODE_LEFT),key==SDL_SCANCODE_RETURN);
        return key!=SDL_SCANCODE_F12 && key!=SDL_SCANCODE_F11;
    }
    if(key==keys[9])v.hud=!v.hud;
    else if(key==keys[8])input.buttons|=Shelter;
    else if(key==keys[7])input.buttons|=Interact;
    else if(key==keys[6])input.buttons|=Jump;
    else return false;
    return true;
}
void Settings::held(const bool* down,Input& input) const {
    input.forward=float(down[keys[0]])-float(down[keys[1]]);
    input.strafe=float(down[keys[3]])-float(down[keys[2]]);
    if(down[keys[4]])input.buttons|=Sprint;
    if(down[keys[5]] || (keys==defaults && down[SDL_SCANCODE_C]))input.buttons|=Crouch;
}
} // namespace undertow
