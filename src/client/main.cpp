#include "audio.hpp"
#include "undertow/field.hpp"
#include "woodland.hpp"
#include "arrival.hpp"
#include "controls.hpp"
#include "motion.hpp"
#include "play.hpp"
#include "renderer.hpp"
#include "inspection.hpp"
#include "frame_wait.hpp"
#include <SDL3/SDL.h>
#include <Windows.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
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
// Seat zero is admitted before the second client is launched. Window order
// alone doesn't guarantee a seat when graphics devices initialize in parallel.
struct RivalWindow {
    PROCESS_INFORMATION process{};
    void start(const Options& opt) {
        if(process.hProcess)return;
        const auto game=executableDir()/L"HuntersWake.exe";
        std::wstring cmd=L"\""+game.wstring()+L"\" --join --side right --map \""+opt.map.wstring()+
            L"\" --port "+std::to_wstring(opt.network.port);
        if(opt.island)cmd+=L" --island";
        if(opt.network.impaired)cmd+=L" --impaired";
        if(opt.silent)cmd+=L" --silent";
        if(opt.hud)cmd+=L" --hud";
        if(opt.captions)cmd+=L" --captions";
        if(opt.speakers)cmd+=L" --speakers";
        STARTUPINFOW info{sizeof info};
        if(!CreateProcessW(game.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&info,&process))
            throw std::runtime_error("Cannot open the second hunter window");
        CloseHandle(process.hThread);
    }
    bool closed() const {
        return process.hProcess&&WaitForSingleObject(process.hProcess,0)==WAIT_OBJECT_0;
    }
    ~RivalWindow() {
        if(!process.hProcess)return;
        if(!closed()) {
            EnumWindows([](HWND handle,LPARAM data)->BOOL {
                DWORD pid{};GetWindowThreadProcessId(handle,&pid);
                if(pid==DWORD(data))PostMessageW(handle,WM_CLOSE,0,0);
                return TRUE;
            },LPARAM(process.dwProcessId));
            WaitForSingleObject(process.hProcess,2000);
        }
        CloseHandle(process.hProcess);
    }
};
// A double click starts the same isolated server used in two-client play.
struct PracticeServer {
    HANDLE process{};
    void start(const Options& opt){
        const auto server=executableDir()/L"undertow_server.exe";
        std::wstring cmd=L"\""+server.wstring()+L"\" --exit-when-empty --map \""+
            opt.map.wstring()+L"\" --port "+std::to_wstring(opt.network.port)+(opt.network.impaired?L" --impaired":L"");
        if(!opt.localDuel)cmd+=L" --practice";
        if(opt.island)cmd+=L" --island";
        cmd+=L" --role ";cmd+=opt.network.hunter(opt.network.startAlien);
        cmd+=L" --opponent ";cmd+=opt.network.hunter(!opt.network.startAlien);
        if(opt.network.difficulty==Difficulty::Veteran)cmd+=L" --difficulty veteran";
        if(opt.network.difficulty==Difficulty::Relaxed)cmd+=L" --difficulty relaxed";
        cmd+=L" --seed "+std::to_wstring(opt.network.seed);
        if(!opt.recording.empty())cmd+=L" --record \""+opt.recording.wstring()+L"\"";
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

struct Sdl {
    SDL_Window* window{};
    Sdl(){ if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS))throw std::runtime_error(SDL_GetError()); }
    ~Sdl() {if(window)SDL_DestroyWindow(window);SDL_Quit();}
};
void pilotInput(Play& game,PracticePilot& pilot,const World& w,Input& input) {
    if(!game.connected())return;
    input=pilot.samplePredicted(w,game.confirmed(),game.player(),game.localMotion());
    input.viewTick=game.confirmed().tick;
    game.steer(input.yaw,input.pitch);
}
// Same local client prediction, transport and control policy without SDL or a GPU.
int probe(const Options& opt,const World& w) {
    Telemetry metrics;
    PracticePilot pilot;
    Play game(w,opt.network,&metrics);
    View view{};
    const auto period=std::chrono::nanoseconds(1000000000ll/opt.fps);
    auto last=Clock::now(),next=last;
    for(int frame=0;frame<opt.frames;++frame) {
        const auto now=Clock::now();
        const float delta=std::chrono::duration<float>(now-last).count();
        last=now;
        if(frame>5)metrics.interval.push_back(delta*1000.f);
        Input input{};
        pilotInput(game,pilot,w,input);
        game.update(delta,input,view);
        if(view.failed)throw std::runtime_error(view.status);
        next+=period;
        if(next+60ms<now)next=now;
        std::this_thread::sleep_until(next);
    }
    if(!view.connected)throw std::runtime_error("No authoritative snapshot received");
    metrics.print(false,opt.fps);
    return 0;
}
int run(Options opt) {
    if(opt.help){
        std::cout<<"Hunters Wake  /  Undertow\n"
            "  --setup | --duel-setup  Choose a hunter, rival and map before starting.\n"
            "  --island  Survival on the full wooded island. Omit for quick station matches.\n"
            "  --practice (default) [--record match.jsonl] | --join [--port N] [--impaired]\n"
            "  --view low|high|quay|pier|strand|tunnel|passage|sluice|bridge|roost|oculus|cyborg|alien|prism|spur|prism-first|spur-first|kestrel|mantle|encounter|overlook|portrait|carapace|claws|pack|cell|run|run-alien|crouch|crouch-alien|focus|shelter|stairs|bay|beacon|pumps|operations|receiver|quayside|guide|guide-alien\n"
            "         switchgear|meters|meters-mid|meters-high|meters-east|salvage|roofline|weather|inlet|grove|apron\n"
            "         shelter-alien|decoy|decoy-alien|spent|latch|latch-alien|shelter-top|shelter-top-alien\n"
            "         temple|nape|crest|gills|blink-alien|profile|profile-alien|back|back-alien|sensor|sensor-front|sensor-left\n"
            "         front|front-alien|jacket|face|blink|boots|chest-alien|stride-alien|gate|gate-sharp|hall|hall-sharp\n"
            "  Island views: south|north|camp|camp-north|bower|river|wood|rise|valley|island\n"
            "         divide|cascade|creek|narrows|moss|fork|ravine|upland|ridge\n"
            "         waterfall|lip|gorge|spray\n"
            "         surf|inlet|foreshore|shallows|ford|riffle|plunge|outflow\n"
            "         causeway|aisle|pool|overlook\n"
            "         kit|kit-alien|bond|bond-alien|bond-locked|timber|hidden\n"
            "         shorebear|bear-bank|bear-warning|bear-head|bear-step|wood-bundle|rainbreak|fieldcraft\n"
            "         ratchet|ratchet-front|ratchet-side|ratchet-top|ratchet-head|ratchet-stride|ratchet-warn\n"
            "         gloam|gloam-front|gloam-side|gloam-top|gloam-head|gloam-stride|gloam-warn|gloam-hide\n"
            "         orison|undertide|orison-first|undertide-first\n"
            "  --role kestrel|rook|mantle|sail --opponent NAME  One cyborg and one alien\n"
            "  --difficulty relaxed|standard|veteran --seed N  Practice settings\n"
            "  --gallery folder --view A --view B  Batch live Vulkan views in one session\n"
            "  --replay input.jsonl [--seat 0|1]  Show the last tick from either seat\n"
            "  --gallery folder --replay input.jsonl --tick N [--tick M ...]  Ordered poses\n"
            "  --camera first|rear|front|left|right  Offline replay camera\n"
            "  --motion --view A [--view B ...] --frames N  Animate named views in sequence\n"
            "  --at-ms N  Set the environment clock for named views or start their animation here\n"
            "  --motion --replay FILE --from-tick N --frames N  Play a timed segment\n"
            "  --metrics  Print a local timing report. --probe --join --frames N runs without a GPU.\n"
            "  --width W --height H --fps N --no-vsync --no-taa --silent --hud --captions --stats\n"
            "  --listen file.wav --replay input.jsonl [--seat 0|1] [--from-tick N]  Offline stereo mix\n"
            "  --listen file.wav --island --view waterfall --view riffle  Six seconds per view\n"
            "  --speakers  Use conventional stereo instead of measured headphone responses\n"
            "  --audio-devices  List playback devices. --audio-device N routes this player even in the background.\n"
            "  --pad N  controller number 1 to 8, 0 disables. Duel assigns the first pad to the right window.\n"
            "  --capture file.png --frames N --hidden --bot --side left|right\n"
            "  --offscreen  Render a view or replay without a desktop window or audio device\n"
            "H toggles senses. Tab opens the island field kit. F1 shows controls. F3 toggles metrics. F11 toggles fullscreen.\n";
        return 0;
    }
    if(opt.listDevices){printAudioDevices();return 0;}
    auto world=readWorld(opt.map);
    if(!opt.setup&&opt.island)expandIsland(world);
    if(opt.offscreen||!opt.listen.empty())return inspectOffscreen(opt,world);
    if(opt.probe)return probe(opt,world);
    const bool inspect=!opt.shot.empty()||!opt.replay.empty();
    View view{};
    if(!opt.side.empty() && opt.pad>=0) SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    Sdl sdl;
    if(opt.setup) {
        Controller picker(opt.pad);
        SDL_Rect desktop{};
        float scale=1.f;
        if(SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(),&desktop))
            scale=std::min({1.f,desktop.w/1376.f,desktop.h/844.f});
        sdl.window=SDL_CreateWindow("Hunters Wake   /   Choose your hunt",int(1280*scale),int(720*scale),
                                    SDL_WINDOW_HIGH_PIXEL_DENSITY);
        if(!sdl.window)throw std::runtime_error(SDL_GetError());
        if(!chooseHunt(sdl.window,picker,opt.network,opt.island,opt.localDuel))return 0;
        SDL_DestroyWindow(sdl.window);sdl.window=nullptr;
        if(opt.island)expandIsland(world);
        if(opt.localDuel) {
            opt.side=L"left";opt.pad=-1;
            SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
        }
    }
    fs::path prefs;
    if(!inspect && !opt.hidden) {
        if(char* dir=SDL_GetPrefPath("Undertow","HuntersWake")) {
            prefs=fs::u8path(dir)/(opt.side==L"right"?"controls-right.txt":"controls.txt");
            SDL_free(dir);
        }
    }
    Settings settings(view,prefs);
    Controller controller(inspect||opt.pilot||opt.hidden?-1:opt.pad);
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
    if(!opt.hidden) {
        SDL_ShowWindow(win);
        if(!inspect && !opt.pilot) {
            controller.read(0.f,true);
            showArrival(win,controller.connected(),view.keys[9].c_str(),opt.island);
        }
    }
    auto scene=readScene(opt.map,world.fingerprint);
    woodland::survey(scene,world);
    const auto rigs=scene.bind;
    Inspection inspection(opt,world,rigs,view);
    if(opt.captions)view.captions=true;
    Telemetry metrics;
    Renderer renderer(win,opt.map.parent_path(),scene,world,opt.vsync,opt.metrics?&metrics:nullptr);
    scene={};
    const bool tour=opt.motion&&opt.island&&!opt.shot.empty()&&!opt.hidden;
    Sound audio(world,opt.map.parent_path(),!opt.silent&&(!inspect||tour)&&(!opt.hidden||opt.audioDevice>=0),opt.audioDevice,opt.speakers);
    PracticeServer server;
    RivalWindow rival;
    PracticePilot pilot;
    std::unique_ptr<Play> game;
    if(!inspect) {
        if(!opt.join)server.start(opt);
        game=std::make_unique<Play>(world,opt.network,opt.metrics?&metrics:nullptr);
    }
    view.hud=opt.hud;view.debug=opt.stats;
    bool running=true,first=true,fullscreen=false;
    bool captureMouse=false,acquiring=false,focused=bool(SDL_GetWindowFlags(win)&SDL_WINDOW_INPUT_FOCUS);
    auto lock=[&](bool enable) {
        captureMouse=enable&&focused&&!opt.hidden&&!inspect&&!opt.pilot;
        SDL_SetWindowRelativeMouseMode(win,captureMouse);
        if(captureMouse) SDL_GetRelativeMouseState(nullptr,nullptr);
    };
    if(opt.side.empty())lock(true);
    std::vector<float> intervals;
    int frame=0;
    int lastRole=-1;
    std::string lastSenses;
    bool padPreferred=opt.side==L"right";
    FrameWait wait;
    auto start=Clock::now(),last=start,next=start;
    float smooth=.01667f;
    fs::path screenshot;
    while(running) {
        const auto now=Clock::now();
        const float delta=std::chrono::duration<float>(now-last).count();last=now;
        const bool measure=frame>5 && delta>.0001 && intervals.size()<100000;
        if(opt.metrics)metrics.startFrame(now,next,measure);
        if(measure)intervals.push_back(delta*1000.f);
        smooth=std::lerp(smooth,std::min(.25f,delta),.08f);
        inspection.begin(view,frame);
        view.frameMs=smooth*1000;view.avgHz=1.f/std::max(smooth,.0001f);
        Input input{};
        bool usedKit=view.kit;
        auto kitAvailable=[&] {
            return world.land&&game&&!view.help&&!opt.pilot&&
                   (view.match.phase==Phase::Prepare||view.match.phase==Phase::Hunt);
        };
        if(!kitAvailable())view.kit=false;
        auto choose=[&](int d){
            const int count=int(recipes.size());view.recipe=(view.recipe+d+count)%count;
        };
        auto craft=[&] {
            usedKit=true;
            auto& r=recipes[view.recipe];Vec3 pos;
            if(craftCheck(world,view.match,view.seat,r,pos)==FieldEvent::None) {
                input.buttons|=r.action;view.kit=false;
            }
        };
        bool click=false,pulseClick=false,trigger=false,pulseTrigger=false;
        SDL_Event event;
        while(SDL_PollEvent(&event)) {
            switch(event.type) {
            case SDL_EVENT_QUIT:case SDL_EVENT_WINDOW_CLOSE_REQUESTED: running=false;break;
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:case SDL_EVENT_WINDOW_RESTORED:renderer.resize();break;
            case SDL_EVENT_WINDOW_FOCUS_LOST: focused=false;click=pulseClick=acquiring=false;lock(false);break;
            case SDL_EVENT_WINDOW_FOCUS_GAINED: focused=true;if(first&&opt.side.empty())lock(true);first=false;break;
            case SDL_EVENT_MOUSE_WHEEL:
                if(view.kit&&event.wheel.y!=0)choose(event.wheel.y>0?-1:1);
                break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                padPreferred=false;
                if(view.kit) {
                    if(event.button.button==SDL_BUTTON_LEFT)craft();
                    if(event.button.button==SDL_BUTTON_RIGHT)view.kit=false;
                    acquiring=true;break;
                }
                if(event.button.button==SDL_BUTTON_LEFT) {
                    if(!captureMouse){lock(true);acquiring=true;}
                    else if(!view.help)click=true;
                } else if(event.button.button==SDL_BUTTON_RIGHT && captureMouse && !view.help)pulseClick=true;
                break;
            case SDL_EVENT_MOUSE_BUTTON_UP:
                if(event.button.button==SDL_BUTTON_LEFT)acquiring=false;
                break;
            case SDL_EVENT_GAMEPAD_AXIS_MOTION:
                if(controller.triggerPress(event.gaxis)&&!view.help)trigger=true;
                if(controller.triggerPress(event.gaxis,true)&&!view.help)pulseTrigger=true;
                break;
            case SDL_EVENT_MOUSE_MOTION:
                if(captureMouse && (event.motion.xrel || event.motion.yrel))padPreferred=false;
                if(game&&captureMouse&&!view.help&&!view.kit)
                    game->turn(event.motion.xrel*view.sensitivity,
                        event.motion.yrel*view.sensitivity*(view.invert?-1.f:1.f));
                break;
            case SDL_EVENT_KEY_DOWN:
                if(event.key.repeat)break;
                padPreferred=false;
                if(event.key.scancode==SDL_SCANCODE_TAB&&kitAvailable()){
                    view.kit=!view.kit;usedKit=true;break;
                }
                if(view.kit){
                    if(event.key.scancode==SDL_SCANCODE_ESCAPE){view.kit=false;break;}
                    if(event.key.scancode==SDL_SCANCODE_F1)view.kit=false;
                    else if(event.key.scancode==SDL_SCANCODE_RETURN){craft();break;}
                    else if(event.key.scancode==SDL_SCANCODE_UP||event.key.scancode==SDL_SCANCODE_W){choose(-1);break;}
                    else if(event.key.scancode==SDL_SCANCODE_DOWN||event.key.scancode==SDL_SCANCODE_S){choose(1);break;}
                    else if(event.key.scancode!=SDL_SCANCODE_F12&&event.key.scancode!=SDL_SCANCODE_F11)break;
                }
                if(settings.press(view,event.key.scancode,input))break;
                switch(event.key.scancode) {
                case SDL_SCANCODE_ESCAPE:
                    if(view.help)view.help=false;
                    else if(captureMouse)lock(false);
                    else running=false;
                    break;
                case SDL_SCANCODE_F3:view.debug=!view.debug;break;
                case SDL_SCANCODE_F11:fullscreen=!fullscreen;SDL_SetWindowFullscreen(win,fullscreen);break;
                case SDL_SCANCODE_F12:
                    screenshot=executableDir()/"captures"/("HuntersWake-"+std::to_string(
                        std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::system_clock::now().time_since_epoch()).count())+".png");break;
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
            const auto mouse=captureMouse?SDL_GetMouseState(nullptr,nullptr):0;
            if(focused&&!view.help&&!view.kit&&!usedKit) {
                settings.held(keys,input);
                if(!acquiring && (mouse&SDL_BUTTON_LMASK))input.buttons|=Focus;
            }
            const auto pad=controller.read(delta,view.help||view.kit);
            const bool available=controller.connected() && (focused||!opt.side.empty());
            if(available && pad.active())padPreferred=true;
            view.pad=padPreferred && available;
            if(available&&pad.kit&&kitAvailable()) {
                view.kit=!view.kit;usedKit=true;
            } else if(available&&view.kit) {
                if(pad.row)choose(pad.row);
                if(pad.guide)view.kit=false;
                else if(pad.accept)craft();
                usedKit=true;
            } else if(available&&!usedKit) {
                if(pad.guide)settings.toggle(view);
                if(pad.senses&&!view.help)view.hud=!view.hud;
                if(pad.tab&&view.help){view.options=!view.options;view.binding=false;}
                if(view.options)settings.option(view,pad.row,pad.adjust,pad.accept && view.option!=6);
                if(!view.help){
                    if(std::hypot(pad.cmd.forward,pad.cmd.strafe)>.01f) {
                        input.forward=pad.cmd.forward;input.strafe=pad.cmd.strafe;
                    }
                    input.buttons|=pad.cmd.buttons;
                    if(view.match.phase==Phase::Result && (pad.cmd.buttons&Jump))input.buttons|=Ready;
                    game->turn(pad.lookX*view.sensitivity,pad.lookY*view.sensitivity*(view.invert?-1.f:1.f));
                }
            }
            const bool pulsePressed=!opt.pilot && ((pulseClick&&captureMouse)||(pulseTrigger&&available));
            if(view.help)input={};
            else if(usedKit||view.kit) {
                const auto choice=input.buttons&craftMask;
                input={};input.buttons=std::uint16_t(choice);
            }
            else if(opt.pilot)pilotInput(*game,pilot,world,input);
            else huntControls(input,view.match.players[view.seat].role,(click&&captureMouse)||(trigger&&available),
                              (mouse&SDL_BUTTON_RMASK)||(available&&pad.secondary));
            if(world.land&&!opt.pilot&&!view.help&&!view.kit&&!usedKit&&view.match.players[view.seat].role==Role::Cyborg&&
               ((mouse&SDL_BUTTON_RMASK)||(available&&pad.secondary)))input.buttons|=Scope;
            game->update(delta,input,view,pulsePressed&&!usedKit&&!view.kit);
            if(!view.paused || !view.help)advanceStride(view,rigs,world,std::clamp(delta,.0f,.125f));
            const int title=int(view.match.players[view.seat].role)+2*int(view.pad);
            if(view.connected && (lastRole!=title || lastSenses!=view.keys[9])){
                lastRole=title;lastSenses=view.keys[9];
                const std::string caption=std::string("Hunters Wake  /  ")+view.match.roster.name(view.match.players[view.seat].role)+
                    (view.pad?"   |   Start  Guide    Back  Senses":"   |   F1  Guide    "+view.keys[9]+"  Senses")+
                    (world.land?(view.pad?"    RB  Kit":"    Tab  Kit"):"");
                SDL_SetWindowTitle(win,caption.c_str());
            }
            if(opt.localDuel&&view.connected) {
                rival.start(opt);
                if(rival.closed())break;
            }
            if(view.failed && opt.hidden)throw std::runtime_error(view.status);
            // Count bounded tests from the first playable snapshot. The two outputs
            // and graphics devices can take very different times to initialize.
            if(opt.hidden && !frame && (!view.connected || (!opt.side.empty() && view.match.phase==Phase::Waiting))) {
                if(Clock::now()-start>std::chrono::seconds(15))
                    throw std::runtime_error("Timed out waiting for local players");
                SDL_Delay(8);next=Clock::now();
                continue;
            }
            audio.update(view,!opt.hidden && !(view.paused && view.help) && (focused||opt.audioDevice>=0));
        }
        if(tour)audio.update(view,focused,true);
        inspection.prepare(view,frame,screenshot);
        if(renderer.present(view,screenshot)) {
            ++frame;screenshot.clear();
            if(opt.frames && frame>=opt.frames) break;
        } else {SDL_Delay(15);}
        if(opt.frames && Clock::now()-start>std::chrono::seconds(opt.frames/10+20))
            throw std::runtime_error("Capture exceeded its frame timeout");
        const int cap=(!focused&&!opt.hidden&&!inspect&&!view.pad&&opt.audioDevice<0)?std::min(30,opt.fps):opt.fps;
        next=FrameWait::nextDeadline(next,now,cap);
        wait.until(next);
    }
    renderer.finishCaptures();
    if(opt.metrics && (game || opt.motion)) {
        metrics.interval.assign(intervals.begin(),intervals.end());
        inspection.report(metrics,view);
    }
    if(!intervals.empty()){
        std::sort(intervals.begin(),intervals.end());
        std::cout<<"Frame intervals (ms) / n "<<intervals.size()<<" / median "<<Telemetry::median(intervals)
                 <<" / p99 "<<intervals[std::size_t(std::ceil(.99*intervals.size()))-1]<<" / max "<<intervals.back()<<std::endl;
    }
    if(game&&opt.hidden&&!view.connected)throw std::runtime_error("No authoritative snapshot received");
    return view.failed?2:0;
}
} // namespace
int wmain(int argc,wchar_t** argv) {
    try {return run(Options(argc,argv,executableDir()));}
    catch(const std::exception& error) {
        std::cerr<<"Hunters Wake: "<<error.what()<<std::endl;
        return 1;
    }
}
