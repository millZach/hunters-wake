#include "audio.hpp"
#include "play.hpp"
#include "renderer.hpp"
#include "undertow/session.hpp"
#include <SDL3/SDL.h>
#include <Windows.h>
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>
#include <vector>

namespace fs=std::filesystem;
namespace {
using namespace undertow;
using Clock=std::chrono::steady_clock;
using namespace std::chrono_literals;
fs::path executableDir() {
    std::wstring s(32768,L'\0');
    auto n=GetModuleFileNameW(nullptr,s.data(),DWORD(s.size()));
    if(!n || n>=s.size()) throw std::runtime_error("Cannot find Hunters Wake executable");
    s.resize(n);return fs::path(s).parent_path();
}
struct Options {
    NetworkOptions network;
    fs::path map=executableDir()/"data"/"station.utw";
    fs::path capture,replay;
    std::wstring shot,side;
    int width=1440,height=810,fps=120,frames{},seat{};
    bool vsync=true,hidden{},join{},hud{},silent{},pilot{},stats{},help{};
    Options(int argc,wchar_t** argv) {
        for(int i=1;i<argc;++i) {
            std::wstring_view a(argv[i]);
            auto value=[&]() -> std::wstring {
                if(++i>=argc)throw std::runtime_error("Missing option value");return argv[i];
            };
            auto number=[&](int lo,int hi) {
                auto s=value();std::size_t consumed=0;
                int x=std::stoi(s,&consumed);
                if(consumed!=s.size()||x<lo||x>hi) throw std::runtime_error("Option out of range");
                return x;
            };
            if(a==L"--map")map=fs::absolute(value());
            else if(a==L"--join")join=true;
            else if(a==L"--port")network.port=std::uint16_t(number(1,65535));
            else if(a==L"--impaired")network.impaired=true;
            else if(a==L"--practice")join=false;
            else if(a==L"--width")width=number(480,5120);
            else if(a==L"--height")height=number(320,2880);
            else if(a==L"--fps")fps=number(15,360);
            else if(a==L"--frames")frames=number(1,36000);
            else if(a==L"--view")shot=value();
            else if(a==L"--replay")replay=fs::absolute(value());
            else if(a==L"--seat")seat=number(0,1);
            else if(a==L"--capture")capture=fs::absolute(value());
            else if(a==L"--side")side=value();
            else if(a==L"--hud")hud=true;
            else if(a==L"--stats")stats=true;
            else if(a==L"--no-vsync")vsync=false;
            else if(a==L"--silent")silent=true;
            else if(a==L"--hidden")hidden=true;
            else if(a==L"--bot")pilot=true;
            else if(a==L"--help"||a==L"-h")help=true;
            else throw std::runtime_error("Unknown option. Run HuntersWake --help.");
        }
        if(!side.empty() && side!=L"left"&&side!=L"right") throw std::runtime_error("Expected --side left or right");
        if(!capture.empty()&&capture.extension()!=L".png") throw std::runtime_error("Capture path must end in .png");
        if(!shot.empty()&&!replay.empty())throw std::runtime_error("Use --view or --replay separately");
        if(!frames&&!capture.empty())frames=(!shot.empty()||!replay.empty())?4:120;
        if(hidden&&!frames) throw std::runtime_error("Hidden runs require a frame limit");
        network.practice=!join;
    }
};
// A double click starts the same isolated server used in two-client play.
struct PracticeServer {
    HANDLE process{};
    void start(const Options& opt){
        const auto server=executableDir()/L"undertow_server.exe";
        std::wstring cmd=L"\""+server.wstring()+L"\" --practice --exit-when-empty --map \""+
            opt.map.wstring()+L"\" --port "+std::to_wstring(opt.network.port)+(opt.network.impaired?L" --impaired":L"");
        STARTUPINFOW info{sizeof info}; PROCESS_INFORMATION child{};
        if(!CreateProcessW(server.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&info,&child))
            throw std::runtime_error("Cannot launch undertow_server.exe next to the game");
        CloseHandle(child.hThread);process=child.hProcess;
        if(WaitForSingleObject(process,230)==WAIT_OBJECT_0)
            throw std::runtime_error("Practice server failed. Is the port already in use?");
    }
    ~PracticeServer(){
        if(process){WaitForSingleObject(process,1250);CloseHandle(process);}
    }
};

View stationStudy(const World& w,std::wstring_view name) {
    View v{};v.match=newMatch(w);v.connected=true;v.showRemote=false;v.seconds=7.125f;
    auto& m=v.match;
    m.phase=Phase::Prepare;m.remaining=32*tickRate;
    for(auto& p:m.players)p.active=true;
    v.eye={-3,eyeStanding,16};v.pitch=.073f;
    if(name==L"low"||name==L"high"){
        v.eye={-4.20f,1.66f,19.68f};v.yaw=.055f;v.pitch=.056f;
    } else if(name==L"tunnel") {
        v.eye={7.56f,1.54f,5.74f};v.yaw=-.039f;
    } else if(name==L"roost") {
        v.eye={-14.42f,1.68f,4.86f};v.yaw=-1.651f;v.pitch=.237f;
    } else if(name==L"bridge") {
        v.eye={1.88f,5.20f,1.68f};v.yaw=-1.95f;v.pitch=-.145f;
    } else if(name==L"alien" || name==L"cyborg") {
        v.seat=name==L"alien"?1:0;
        v.eye=xyz(m.players[v.seat].feet)+glm::vec3(0,eyeStanding,0);
        v.yaw=m.players[v.seat].yaw;
    } else if(name==L"mantle"||name==L"kestrel") {
        v.seat=name==L"mantle"?0:1;
        v.showRemote=true;v.eye={-2.93f,1.21f,9.6f};v.yaw=.0f;v.pitch=-.167f;
        auto& subject=m.players[1-v.seat];subject.feet={-2.93f,0,7.82f};subject.yaw=2.76f;
    } else if(name==L"encounter") {
        v.showRemote=true;v.eye={3.2f,1.64f,14.1f};v.yaw=.62f;v.pitch=-.115f;
        m.players[1].feet={5.62f,0,10.6f};m.players[1].yaw=-2.6f;
    } else if(name==L"overlook") {
        v.eye={-27,18,31};v.yaw=.708f;v.pitch=-.358f;
    } else throw std::runtime_error("Unknown view. Run HuntersWake --help for the list.");
    if(name==L"high"||name==L"tunnel"||name==L"bridge") {
        m.water=.75f;m.phase=Phase::Hunt;m.remaining=80*tickRate;v.hunt=1;
    }
    return v;
}
View replayView(const World& w,const Options& opt) {
    std::ifstream file(opt.replay);
    if(!file)throw std::runtime_error("Cannot open replay file");
    Session session(w);
    session.replay(file);
    View v{};
    v.match=session.match();v.seat=opt.seat;v.connected=true;
    const auto& me=v.match.players[v.seat];
    const auto& other=v.match.players[1-v.seat];
    v.eye=xyz(me.feet)+glm::vec3(0,me.crouched?eyeLow:eyeStanding,0);
    v.yaw=me.yaw;v.pitch=me.pitch;v.seconds=v.match.tick*dt;
    v.hunt=(v.match.phase==Phase::Hunt||v.match.phase==Phase::Result)?1.f:0.f;
    v.remoteSpeed=std::min(1.f,std::hypot(other.velocity.x,other.velocity.z)*.25f);
    v.stride=v.seconds*v.remoteSpeed*8.32f;
    Vec3 position;
    v.placeable=canPlace(w,v.match,v.seat,position);
    v.nearby=nearbyPickup(w,v.match,v.seat)>=0;
    std::cout<<"Replay / seat "<<v.seat<<" / tick "<<v.match.tick<<" / round "<<v.match.round<<std::endl;
    return v;
}
struct Sdl {
    SDL_Window* window{};
    Sdl(){ if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS))throw std::runtime_error(SDL_GetError()); }
    ~Sdl() {if(window)SDL_DestroyWindow(window);SDL_Quit();}
};
int run(const Options& opt) {
    if(opt.help){
        std::cout<<"Hunters Wake  /  Undertow\n"
            "  --practice (default) | --join [--port N] [--impaired]\n"
            "  --view low|high|tunnel|bridge|roost|cyborg|alien|kestrel|mantle|encounter|overlook\n"
            "  --replay input.jsonl [--seat 0|1]  Show the last tick from either seat\n"
            "  --width W --height H --fps N --no-vsync --silent --hud --stats\n"
            "  --capture file.png --frames N --hidden --bot --side left|right\n"
            "H toggles senses. F1 shows controls. F3 toggles metrics. F11 toggles fullscreen.\n";
        return 0;
    }
    auto world=readWorld(opt.map);
    const bool inspect=!opt.shot.empty()||!opt.replay.empty();
    View view{};
    if(!opt.replay.empty())view=replayView(world,opt);
    else if(inspect)view=stationStudy(world,opt.shot);
    auto scene=readScene(opt.map,world.fingerprint);
    Sdl sdl;
    int width=opt.width,height=opt.height;
    SDL_Rect area{};
    if(!opt.hidden&&!opt.side.empty()&&SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(),&area)){
        width=std::min(width,area.w/2-14);height=std::min({height,area.h-75,int(width*.65f)});
    }
    auto flags=SDL_WINDOW_VULKAN|SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY|SDL_WINDOW_HIDDEN;
    sdl.window=SDL_CreateWindow("Hunters Wake",width,height,flags);
    auto* win=sdl.window;
    if(!win)throw std::runtime_error(SDL_GetError());
    if(!opt.side.empty()&&area.w>0) SDL_SetWindowPosition(win,
        area.x+(opt.side==L"left"?7:area.w/2+7),area.y+std::max(36,(area.h-height)/2));
    SDL_SetWindowMinimumSize(win,480,320);
    if(!opt.hidden) SDL_ShowWindow(win);
    Renderer renderer(win,opt.map.parent_path(),scene,world,opt.vsync);
    scene={};
    Sound audio(!opt.silent&&!inspect&&!opt.hidden);
    PracticeServer server;
    std::unique_ptr<Play> game;
    if(!inspect) {
        if(!opt.join)server.start(opt);
        game=std::make_unique<Play>(world,opt.network);
    }
    view.hud=opt.hud;view.debug=opt.stats;
    bool running=true,first=true,fullscreen=false;
    bool captureMouse=false,focused=bool(SDL_GetWindowFlags(win)&SDL_WINDOW_INPUT_FOCUS);
    auto lock=[&](bool enable) {
        captureMouse=enable&&focused&&!opt.hidden&&!inspect&&!opt.pilot;
        SDL_SetWindowRelativeMouseMode(win,captureMouse);
        if(captureMouse) SDL_GetRelativeMouseState(nullptr,nullptr);
    };
    if(opt.side.empty())lock(true);
    std::vector<double> intervals;
    int frame=0;
    int lastRole=-1;
    auto start=Clock::now(),last=start,next=start;
    float smooth=.01667f;
    fs::path screenshot;
    while(running) {
        auto now=Clock::now();
        const float delta=std::chrono::duration<float>(now-last).count();last=now;
        if(frame>5 && delta>.0001 && intervals.size()<100000)intervals.push_back(delta*1000.);
        smooth=std::lerp(smooth,std::min(.25f,delta),.08f);
        view.frameMs=smooth*1000;view.avgHz=1.f/std::max(smooth,.0001f);
        Input input{};
        SDL_Event event;
        while(SDL_PollEvent(&event)) {
            switch(event.type) {
            case SDL_EVENT_QUIT:case SDL_EVENT_WINDOW_CLOSE_REQUESTED: running=false;break;
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:case SDL_EVENT_WINDOW_RESTORED:renderer.resize();break;
            case SDL_EVENT_WINDOW_FOCUS_LOST: focused=false;lock(false);break;
            case SDL_EVENT_WINDOW_FOCUS_GAINED: focused=true;if(first&&opt.side.empty())lock(true);first=false;break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                if(!captureMouse&&event.button.button==SDL_BUTTON_LEFT)lock(true);
                break;
            case SDL_EVENT_MOUSE_MOTION:
                if(game&&captureMouse&&!view.help)game->turn(event.motion.xrel,event.motion.yrel);
                break;
            case SDL_EVENT_KEY_DOWN:
                if(event.key.repeat)break;
                switch(event.key.scancode) {
                case SDL_SCANCODE_ESCAPE:
                    if(view.help)view.help=false;
                    else if(captureMouse)lock(false);
                    else running=false;
                    break;
                case SDL_SCANCODE_H:view.hud=!view.hud;break;
                case SDL_SCANCODE_F1:view.help=!view.help;break;
                case SDL_SCANCODE_F3:view.debug=!view.debug;break;
                case SDL_SCANCODE_F11:fullscreen=!fullscreen;SDL_SetWindowFullscreen(win,fullscreen);break;
                case SDL_SCANCODE_F12:
                    screenshot=executableDir()/"captures"/("HuntersWake-"+std::to_string(
                        std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::system_clock::now().time_since_epoch()).count())+".png");break;
                case SDL_SCANCODE_E:if(!view.help)input.buttons|=Interact;break;
                case SDL_SCANCODE_Q:if(!view.help)input.buttons|=Shelter;break;
                case SDL_SCANCODE_SPACE:if(!view.help)input.buttons|=Jump;break;
                case SDL_SCANCODE_RETURN:input.buttons|=Ready;break;
                default:break;
                }
                break;
            default:break;
            }
        }
        if(!running)break;
        if(game){
            const auto keys=SDL_GetKeyboardState(nullptr);
            if(focused&&!view.help) {
                input.forward=float(keys[SDL_SCANCODE_W])-float(keys[SDL_SCANCODE_S]);
                input.strafe=float(keys[SDL_SCANCODE_D])-float(keys[SDL_SCANCODE_A]);
                if(keys[SDL_SCANCODE_LSHIFT]) input.buttons|=Sprint;
                if(keys[SDL_SCANCODE_LCTRL]||keys[SDL_SCANCODE_C])input.buttons|=Crouch;
                if(captureMouse&&(SDL_GetMouseState(nullptr,nullptr)&SDL_BUTTON_LMASK))input.buttons|=Focus;
            }
            if(opt.pilot&&game->connected()) {
                input=practiceInput(world,game->confirmed(),game->player());
                game->turn(std::remainder(input.yaw-view.yaw,6.2831853f)/.00204f,(view.pitch-input.pitch)/.00204f);
            }
            game->update(delta,input,view);
            if(view.connected && lastRole!=int(view.match.players[view.seat].role)){
                lastRole=int(view.match.players[view.seat].role);
                SDL_SetWindowTitle(win,lastRole?"Hunters Wake  /  Mantle":"Hunters Wake  /  Kestrel");
            }
            if(view.failed && opt.hidden)throw std::runtime_error(view.status);
            audio.update(view,focused);
        }
        if(opt.frames && frame+1==opt.frames && !opt.capture.empty())screenshot=opt.capture;
        if(renderer.present(view,screenshot)) {
            ++frame;screenshot.clear();
            if(opt.frames && frame>=opt.frames) break;
        } else {SDL_Delay(15);}
        if(opt.frames && Clock::now()-start>std::chrono::seconds(opt.frames/10+20))
            throw std::runtime_error("Capture exceeded its frame timeout");
        const int cap=(!focused&&!opt.hidden&&!inspect)?std::min(30,opt.fps):opt.fps;
        next+=std::chrono::nanoseconds(1000000000ll/cap);
        now=Clock::now();
        if(next>now+1ms) SDL_DelayPrecise(std::chrono::duration_cast<std::chrono::nanoseconds>(next-now).count());
        else if(next+60ms<now)next=now;
    }
    if(!intervals.empty()){
        std::sort(intervals.begin(),intervals.end());
        std::cout<<"Frame intervals (ms) / n "<<intervals.size()<<" / median "<<intervals[intervals.size()/2]
                 <<" / p99 "<<intervals[std::size_t((intervals.size()-1)*.99)]<<" / max "<<intervals.back()<<std::endl;
    }
    if(game&&opt.hidden&&!view.connected)throw std::runtime_error("No authoritative snapshot received");
    return view.failed?2:0;
}
} // namespace
int wmain(int argc,wchar_t** argv) {
    try {return run(Options(argc,argv));}
    catch(const std::exception& error) {
        std::cerr<<"Hunters Wake: "<<error.what()<<std::endl;
        return 1;
    }
}
