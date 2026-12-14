#include "controls.hpp"
#include "tick_buttons.hpp"
#include <array>
#include <filesystem>
#include <iostream>
#include <stdexcept>
using namespace undertow;
namespace {
void require(bool ok,const char* reason) { if(!ok)throw std::runtime_error(reason); }
}
int main() try {
    TickButtons ticks;
    ticks.sample(0,true,true);
    ticks.sample(Sprint|Jump,false,true);
    ticks.sample(Sprint,false,true);
    require(ticks.take()==(Sprint|Jump|Focus) && ticks.take()==Sprint,"Short pulse lost or repeated");
    ticks.sample(Focus,false,true);
    ticks.sample(0,false,true);
    require(ticks.take()==Focus && !ticks.take(),"Trigger released before a tick");
    ticks.sample(0,true,false);
    require(!ticks.take(),"Click latched into cyborg focus");
    ticks.sample(Focus,false,false);
    require(ticks.take()==Focus && ticks.take()==Focus,"Held focus lost on a catch-up tick");
    ticks.sample(0,false,false);
    require(!ticks.take(),"Held focus stuck after release");
    require(SDL_Init(SDL_INIT_GAMEPAD|SDL_INIT_EVENTS),SDL_GetError());
    int count=0;
    SDL_free(SDL_GetGamepads(&count));
    std::cout<<"Physical gamepads reported by SDL: "<<count<<'\n';
    SDL_VirtualJoystickDesc desc{};
    SDL_INIT_INTERFACE(&desc);
    desc.type=SDL_JOYSTICK_TYPE_GAMEPAD;desc.naxes=SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;desc.name="Undertow test device";
    auto id=SDL_AttachVirtualJoystick(&desc);
    require(id!=0,"Could not attach virtual pad");
    auto joystick=SDL_OpenJoystick(id);
    require(joystick!=nullptr,"Virtual pad did not open");
    int n=0;
    auto ids=SDL_GetGamepads(&n);
    int index=-1;
    for(int i=0;i<n;++i) if(ids[i]==id)index=i;
    SDL_free(ids);
    require(index>=0,"No gamepad mapping");
    {
        Controller right(index),left(-1);
        auto pad=right.read(1.f/120,false);
        require(!pad.active(),"Idle pad claimed input");
        require(right.connected()&&!left.connected(),"Controller ownership");
        SDL_GamepadAxisEvent axis{};
        axis.which=id;axis.axis=SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;axis.value=12000;
        require(!left.triggerPress(axis) && right.triggerPress(axis) && !right.triggerPress(axis),
                "Trigger edge must belong to the assigned window and fire once");
        axis.value=0;
        require(!right.triggerPress(axis),"Release counts as another pulse");
        SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_LEFTY,-32767);
        SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_RIGHTX,19000);
        SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,30000);
        SDL_SetJoystickVirtualButton(joystick,SDL_GAMEPAD_BUTTON_WEST,true);
        SDL_UpdateJoysticks();
        pad=right.read(1.f/120,false);
        require(pad.active() && pad.cmd.forward>.99f && pad.lookX>0 && (pad.cmd.buttons&Interact) &&
                (pad.cmd.buttons&Focus),"Pad movement, trigger or edge");
        require(!(right.read(.01f,false).cmd.buttons&Interact),"Repeated pickup");
        require(left.read(.01f,false).cmd.forward==0,"Two windows consumed the same pad");
        SDL_CloseJoystick(joystick);
        require(SDL_DetachVirtualJoystick(id),"Detach");
        SDL_UpdateJoysticks();
        require(right.read(.01f,false).cmd.buttons==0&&!right.connected(),"Input stuck on detach");
    }
    View v;Input input{};
    Settings controls(v);
    controls.press(v,SDL_SCANCODE_F1,input);
    controls.press(v,SDL_SCANCODE_TAB,input);
    require(v.options&&v.help,"Options not active");
    controls.option(v,0,1,false);
    require(v.sensitivity>1,"Look response");
    v.option=6;v.rebind=0;
    controls.option(v,0,0,true);
    controls.press(v,SDL_SCANCODE_D,input);
    require(v.keys[0]=="D"&&v.keys[3]=="W","Duplicate binding did not swap keys");
    controls.press(v,SDL_SCANCODE_F1,input);
    std::array<bool,SDL_SCANCODE_COUNT> keys{};
    keys[SDL_SCANCODE_D]=true;
    controls.held(keys.data(),input);
    require(input.forward==1&&input.strafe==0,"Rebound keyboard state");
    std::cout<<"Independent pad and keyboard input, hot unplug, remapping and options passed.\n";
    SDL_Quit();return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<' '<<SDL_GetError()<<'\n';SDL_Quit();return 1;}
