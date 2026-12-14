#include "audio.hpp"
#include "controls.hpp"
#include "motion.hpp"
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
    fs::path capture,replay,listen,recording,gallery;
    std::vector<std::wstring> studies;
    std::vector<std::uint32_t> ticks;
    int fromTick{},pad{-2},audioDevice{-1};
    bool listDevices{};
    std::wstring shot,side,camera=L"first";
    int width=1440,height=810,fps=120,frames{},seat{};
    bool motion{},probe{},metrics{},temporal=true,vsync=true,hidden{},join{},hud{},silent{},pilot{},stats{},help{};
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
            else if(a==L"--role") {
                const auto role=value();
                if(role!=L"kestrel" && role!=L"mantle")throw std::runtime_error("Expected kestrel or mantle");
                network.startAlien=role==L"mantle";
            } else if(a==L"--difficulty") {
                const auto mode=value();
                if(mode==L"relaxed")network.difficulty=Difficulty::Relaxed;
                else if(mode==L"veteran")network.difficulty=Difficulty::Veteran;
                else if(mode!=L"standard")throw std::runtime_error("Expected relaxed, standard or veteran");
            } else if(a==L"--seed") {
                const auto seed=value();
                if(seed.empty()||seed.size()>10 || seed.find_first_not_of(L"0123456789")!=seed.npos ||
                   std::stoull(seed)>4294967295ull)throw std::runtime_error("Expected an unsigned 32-bit seed");
                network.seed=std::uint32_t(std::stoull(seed));
            }
            else if(a==L"--width")width=number(480,5120);
            else if(a==L"--height")height=number(320,2880);
            else if(a==L"--fps")fps=number(15,360);
            else if(a==L"--frames")frames=number(1,1296000);
            else if(a==L"--tick")ticks.push_back(number(1,10000000));
            else if(a==L"--view"){shot=value();studies.push_back(shot);}
            else if(a==L"--gallery")gallery=fs::absolute(value());
            else if(a==L"--replay")replay=fs::absolute(value());
            else if(a==L"--record")recording=fs::absolute(value());
            else if(a==L"--seat")seat=number(0,1);
            else if(a==L"--listen")listen=fs::absolute(value());
            else if(a==L"--from-tick")fromTick=number(0,10000000);
            else if(a==L"--capture")capture=fs::absolute(value());
            else if(a==L"--side")side=value();
            else if(a==L"--hud")hud=true;
            else if(a==L"--stats")stats=true;
            else if(a==L"--camera")camera=value();
            else if(a==L"--motion")motion=true;
            else if(a==L"--probe")probe=true;
            else if(a==L"--metrics")metrics=true;
            else if(a==L"--no-vsync")vsync=false;
            else if(a==L"--no-taa")temporal=false;
            else if(a==L"--pad")pad=number(0,8)-1;
            else if(a==L"--audio-devices")listDevices=true;
            else if(a==L"--audio-device")audioDevice=number(0,65535);
            else if(a==L"--silent")silent=true;
            else if(a==L"--hidden")hidden=true;
            else if(a==L"--bot")pilot=true;
            else if(a==L"--help"||a==L"-h")help=true;
            else throw std::runtime_error("Unknown option. Run HuntersWake --help.");
        }
        if(camera!=L"first" && (replay.empty() || hud || !listen.empty() ||
           (camera!=L"front"&&camera!=L"rear"&&camera!=L"left"&&camera!=L"right")))
            throw std::runtime_error("Use --camera first|front|rear|left|right with a replay without HUD");
        if(motion) {
            if(!frames||frames>36000||!fromTick||replay.empty()||!listen.empty()||
               !ticks.empty()||!gallery.empty()||!shot.empty()||probe||join)
                throw std::runtime_error("Use --motion --replay FILE --from-tick N --frames N");
            const int count=((frames-1)*tickRate+fps-1)/fps+1;
            for(int i=0;i<count;++i)ticks.push_back(fromTick+i);
        } else if(!ticks.empty()) {
            if(gallery.empty()||replay.empty()||!studies.empty()||!listen.empty()||
               !std::is_sorted(ticks.begin(),ticks.end()) ||
               std::adjacent_find(ticks.begin(),ticks.end())!=ticks.end())
                throw std::runtime_error("Use --gallery --replay with increasing, distinct --tick values");
            for(auto t:ticks)studies.push_back(L"seat-"+std::to_wstring(seat)+L"-tick-"+std::to_wstring(t));
        }
        if(!gallery.empty()) {
            if(studies.empty()||studies.size()>24||!capture.empty()||!recording.empty()||
               (ticks.empty()&&!replay.empty()))
                throw std::runtime_error("Use --gallery with 1..24 station views or replay ticks");
            hidden=true;fps=30;frames=int(studies.size())*4;
            if(ticks.empty())shot=studies.front();
            fs::create_directories(gallery);
        }
        if(!side.empty() && side!=L"left"&&side!=L"right") throw std::runtime_error("Expected --side left or right");
        if(!capture.empty()&&capture.extension()!=L".png") throw std::runtime_error("Capture path must end in .png");
        if(!shot.empty()&&!replay.empty())throw std::runtime_error("Use --view or --replay separately");
        if(!frames&&!capture.empty())frames=(!shot.empty()||!replay.empty())?4:120;
        if(probe && (!join || !frames || !shot.empty() || !replay.empty() || !capture.empty()))
            throw std::runtime_error("Use --probe with --join and --frames N, without a capture");
        if(!probe && frames>36000)throw std::runtime_error("Use at most 36000 rendered frames");
        if(audioDevice>=0&&(silent||!shot.empty()||!replay.empty()||probe))
            throw std::runtime_error("--audio-device requires live play with audio enabled");
        if(hidden&&!frames) throw std::runtime_error("Hidden runs require a frame limit");
        if(!recording.empty() && (join||!shot.empty()||!replay.empty()||
           recording.extension()!=L".jsonl"||fs::exists(recording)))
            throw std::runtime_error("Use --record with a new .jsonl file in practice or on the server");
        if(pad==-2)pad=side==L"left"?-1:0;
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
        if(opt.network.startAlien)cmd+=L" --role mantle";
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

View stationStudy(const World& w,std::wstring_view name) {
    View v{};v.match=newMatch(w);v.connected=true;v.showRemote=false;v.seconds=7.125f;
    auto& m=v.match;
    m.phase=Phase::Prepare;m.remaining=prepTicks;
    for(auto& p:m.players)p.active=true;
    v.eye={-3,eyeStanding,16};v.pitch=.073f;
    if(name==L"low"||name==L"high"){
        v.eye={-4.20f,1.66f,19.68f};v.yaw=.055f;v.pitch=.056f;
    } else if(name==L"quay") {
        v.eye={7.20f,1.72f,18.66f};v.yaw=-.46f;v.pitch=.079f;v.fov=59.f;
    } else if(name==L"pier") {
        v.eye={-4.32f,1.57f,3.97f};v.yaw=-.418f;v.pitch=.104f;v.fov=64.f;
    } else if(name==L"strand") {
        v.eye={-5.908f,.917f,3.711f};v.yaw=.432f;v.pitch=-.396f;v.fov=52.f;
    } else if(name==L"tunnel") {
        v.eye={7.56f,1.54f,5.74f};v.yaw=-.039f;
    } else if(name==L"roost") {
        v.eye={-14.42f,1.68f,4.86f};v.yaw=-1.651f;v.pitch=.237f;
    } else if(name==L"beacon"){
        v.eye=xyz(w.beacon)+glm::vec3(.15f,1.621f,3.47f);
        v.yaw=-.022f;v.pitch=-.48f;
        m.water=.75f;m.phase=Phase::Hunt;m.remaining=beaconTicks-60;v.hunt=1;
    } else if(name==L"guide"||name==L"guide-alien"){
        v.help=true;v.seat=name==L"guide"?0:1;v.eye={-4.2f,1.65f,19.65f};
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
    } else if(name==L"portrait" || name==L"carapace" || name==L"pack" || name==L"claws") {
        v.seat=(name==L"carapace" || name==L"claws")?0:1;
        v.showRemote=true;
        auto& subject=m.players[1-v.seat];subject.feet={-2.93f,0,7.82f};subject.yaw=2.94f;
        v.eye={-2.91f,1.602f,v.seat?8.273f:8.63f};v.yaw=0.f;v.pitch=-.056f;
        if(name==L"pack") {v.eye.z=7.10f;v.yaw=3.14159265f;v.pitch=-.36f;}
        if(name==L"claws") {v.eye={-3.14f,.65f,8.72f};v.pitch=-.34f;}
    } else if(name==L"sensor" || name==L"sensor-front" || name==L"sensor-left") {
        v.seat=1;v.showRemote=true;
        auto& subject=m.players[0];subject.feet={-4.64f,0,8.38f};
        subject.yaw=name==L"sensor"?.18f:name==L"sensor-front"?1.53f:2.41f;
        subject.aiming=true;v.remoteAim=1;
        v.eye=xyz(subject.feet)+glm::vec3(1.47f,1.496f,-.052f);
        v.fov=36.f;v.yaw=-1.57079633f;v.pitch=-.087f;
    } else if(name==L"front"||name==L"front-alien"||name==L"jacket"||name==L"boots"||
              name==L"face"||name==L"blink"||name==L"chest-alien"||name==L"stride-alien"){
        // A long lens at joint height keeps silhouette comparisons consistent.
        const bool alien=name.ends_with(L"-alien"),full=name.starts_with(L"front");
        v.seat=alien?0:1;
        v.showRemote=true;
        auto& subject=m.players[1-v.seat];subject.feet={-4.64f,0,8.38f};
        const bool portrait=name==L"face"||name==L"blink";
        if(name==L"blink")v.seconds=.159f;
        subject.yaw=portrait?1.574f:full?1.57f:1.24f;
        const float y=full?(alien?.941f:.91f):portrait?1.632f:name==L"boots"?.294f:name==L"stride-alien"?.52f:1.272f;
        v.eye=xyz(subject.feet)+glm::vec3(full?4.28f:portrait?1.47f:2.03f,y,0);
        v.fov=full?(alien?27.47f:25.9f):portrait?13.8f:name==L"stride-alien"?31.f:20.9f;
        v.yaw=-1.57079633f;v.pitch=0.f;
    } else if(name==L"temple" || name==L"nape" || name==L"crest" || name==L"gills" ||
              name==L"profile" || name==L"profile-alien" || name==L"back" || name==L"back-alien") {
        const bool alien=name==L"gills" || name==L"crest" || name.ends_with(L"-alien");
        const bool full=name.starts_with(L"profile") || name.starts_with(L"back");
        v.seat=alien?0:1;
        v.showRemote=true;
        auto& subject=m.players[1-v.seat];
        subject.feet={-4.64f,0,8.38f};
        subject.yaw=name.starts_with(L"back")?-1.57f:name.starts_with(L"profile")?0.f:
                    name==L"temple"?.81f:name==L"nape"?-1.232f:name==L"crest"?1.13f:.39f;
        subject.pitch=full?0.f:-.08f;
        v.eye=xyz(subject.feet)+glm::vec3(full?3.01f:alien?1.46f:1.14f,full?.962f:alien?1.648f:1.606f,full?0.f:alien?-.19f:-.092f);
        v.fov=full?39.f:alien?29.f:25.f;v.yaw=-1.57079633f;v.pitch=full?-.021f:-.057f;
    } else if(name==L"shelter") {
        m.players[0].deployed=true;m.players[0].shelter={-3.34f,0,8.37f};
        v.eye={-4.73f,1.238f,10.82f};v.yaw=.51f;v.pitch=-.12f;
    } else if(name==L"stairs") {
        v.eye={2.92f,2.36f,8.418f};v.yaw=-.38f;v.pitch=.041f;
    } else if(name==L"bay") {
        v.eye={-5.51f,1.44f,7.55f};v.yaw=-.806f;v.pitch=-.226f;
    } else if(name==L"cell") {
        v.eye={-2.68f,.78f,11.94f};v.yaw=.57f;v.pitch=-.46f;
    } else if(name==L"crouch" || name==L"crouch-alien" || name==L"run" || name==L"run-alien" || name==L"focus") {
        v.seat=name.ends_with(L"-alien")?0:1;
        v.showRemote=true;v.eye={-2.93f,1.02f,9.61f};v.yaw=0;v.pitch=-.09f;
        auto& subject=m.players[1-v.seat];subject.feet={-2.93f,0,7.82f};subject.yaw=2.15f;
        if(name.starts_with(L"crouch")) {subject.crouched=true;v.remoteLow=1;}
        if(name.starts_with(L"run")) {subject.velocity={5.39f,0,3.42f};v.remoteSpeed=1;v.stride=1.92f;}
        if(name==L"focus"){subject.aiming=true;v.remoteAim=1;}
    } else if(name==L"encounter") {
        v.showRemote=true;v.eye={3.2f,1.64f,14.1f};v.yaw=.62f;v.pitch=-.115f;
        m.players[1].feet={5.62f,0,10.6f};m.players[1].yaw=-2.6f;
    } else if(name==L"overlook") {
        v.eye={-27,18,31};v.yaw=.708f;v.pitch=-.358f;
    } else throw std::runtime_error("Unknown view. Run HuntersWake --help for the list.");
    if(name==L"high"||name==L"quay"||name==L"tunnel"||name==L"bridge") {
        m.water=.75f;m.phase=Phase::Hunt;m.remaining=80*tickRate;v.hunt=1;
    }
    return v;
}
// Offline only. Look at the selected player from a fixed relative bearing.
// Shorten the arm against world geometry before each rendering pass.
void orbit(View& v,const World& w,std::wstring_view camera) {
    if(camera==L"first")return;
    const auto& p=v.match.players[v.seat];
    constexpr float pi=3.14159265f;
    const float heading=p.yaw+(camera==L"rear"?0.f:camera==L"front"?pi:
                              camera==L"left"?pi*.5f:-pi*.5f);
    const glm::vec3 target=xyz(bodyOrigin(p))+glm::vec3(0,.96f-.327f*v.localLow,0);
    const glm::vec3 behind(-std::sin(heading),.219f,std::cos(heading));
    auto asVec=[](glm::vec3 p){return Vec3{p.x,p.y,p.z};};
    float range=3.37f;
    // A highly foreshortened camera is less useful than a small rise.
    for(float height:{0.f,.53f,1.12f,1.90f}) {
        for(float r=3.37f;r>range-.01f;r-=.13f) {
            auto eye=target+behind*r+glm::vec3(0,height,0);
            if(lineOfSight(w,v.match,asVec(target),asVec(eye))) {
                v.eye=eye;v.yaw=heading;
                v.pitch=-std::atan2(eye.y-target.y,r);
                v.fov=std::clamp(228.f/(r+1.02f),43.f,86.f);
                v.observer=true;v.hud=false;
                return;
            }
        }
        range=1.43f;
    }
    // Cornered players may have no clear view along the chosen direction.
    v.eye=target+glm::vec3(0,1.93f,0)+behind*.24f;
    v.yaw=heading;v.pitch=-1.45f;v.fov=80.f;v.observer=true;v.hud=false;
}
// A replay owns one simulation. Accumulate poses over its ticks, retaining
// only the requested moments. A missing tick fails before any PNG is written.
std::vector<View> replayViews(const World& w,const Options& opt,const std::array<BindPose,2>& rigs) {
    std::ifstream file(opt.replay);
    if(!file)throw std::runtime_error("Cannot open replay file");
    Session session(w);
    std::vector<View> views;
    View v{};v.seat=opt.seat;v.connected=true;v.body=true;
    auto capture=[&](const Match& m) {
        v.match=m;
        v.seconds=m.tick*dt;
        const auto& me=m.players[v.seat];
        const auto& other=m.players[1-v.seat];
        v.eye=xyz(bodyOrigin(me))+glm::vec3(0,glm::mix(eyeStanding,eyeLow,v.localLow),0);
        v.yaw=me.yaw;v.pitch=me.pitch;
        v.hunt=(m.phase==Phase::Hunt||m.phase==Phase::Result)?1.f:0.f;
        v.remoteSpeed=std::min(1.f,std::hypot(other.velocity.x,other.velocity.z)*.25f);
        Vec3 position;
        v.placeable=canPlace(w,m,v.seat,position);
        v.nearby=nearbyPickup(w,m,v.seat)>=0;
        views.push_back(v);
        orbit(views.back(),w,opt.camera);
        if(!opt.motion)std::cout<<"Replay / seat "<<v.seat<<" / tick "<<m.tick<<" / round "<<m.round<<std::endl;
    };
    session.onTick=[&](const Match& m) {
        if(v.match.round!=m.round || v.match.tick>=m.tick) {
            v.localStride=v.stride=v.localLow=v.remoteLow=v.localAim=v.remoteAim=0;
            v.reach={};
        }
        const auto& me=m.players[v.seat];
        const auto& other=m.players[1-v.seat];
        const auto advance=[](float phase,const Hunter& p) {
            return std::fmod(phase+dt*strideRate(std::hypot(p.velocity.x,p.velocity.z)),6.2831853f);
        };
        updateGestures(v,m,dt,w);
        v.seconds=m.tick*dt;
        v.stride=advance(v.stride,other);
        v.localStride=advance(v.localStride,me);
        v.localLow=std::lerp(v.localLow,float(me.crouched),1-std::exp(-19.f*dt));
        v.remoteLow=std::lerp(v.remoteLow,float(other.crouched),1-std::exp(-17.f*dt));
        v.localAim=std::lerp(v.localAim,float(me.aiming),1-std::exp(-15.f*dt));
        v.remoteAim=std::lerp(v.remoteAim,float(other.aiming),1-std::exp(-15.f*dt));
        v.match=m;
        advanceStride(v,rigs,w,dt);
        if(views.size()<opt.ticks.size()&&m.tick==opt.ticks[views.size()])capture(m);
    };
    session.replay(file);
    if(opt.ticks.empty())capture(session.match());
    if(views.size()<opt.ticks.size())throw std::runtime_error("Replay never reaches requested tick "+
        std::to_string(opt.ticks[views.size()]));
    return views;
}
// Playback is indexed by the requested frame, independent of machine speed.
// Sample between tick poses only across continuous movement. Cuts, recalls
// and state transitions always begin on their actual recorded tick.
View playback(const std::vector<View>& timeline,int frame,int hz) {
    const int time=frame*tickRate;
    const auto index=std::size_t(time/hz);
    const auto& a=timeline.at(index);
    if(index+1>=timeline.size()||!(time%hz))return a;
    const auto& b=timeline[index+1];
    if(a.match.phase!=b.match.phase||a.match.round!=b.match.round||
       a.match.players[0].recalled!=b.match.players[0].recalled||
       a.match.players[1].recalled!=b.match.players[1].recalled)return a;
    View v=a;
    float t=float(time%hz)/hz;
    auto vec=[&](Vec3 u,Vec3 w){
        const auto p=glm::mix(xyz(u),xyz(w),t);
        return Vec3{p.x,p.y,p.z};
    };
    auto angle=[&](float u,float w){return u+t*std::remainder(w-u,6.28318531f);};
    for(int i=0;i<2;++i) {
        auto& p=v.match.players[i];
        const auto& q=b.match.players[i];
        p.feet=vec(p.feet,q.feet);p.velocity=vec(p.velocity,q.velocity);
        p.yaw=angle(p.yaw,q.yaw);p.pitch=std::lerp(p.pitch,q.pitch,t);
        p.focus=std::lerp(p.focus,q.focus,t);
        auto& gait=v.gait[i];
        if(gait.ready&&b.gait[i].ready) {
            gait.low=std::lerp(gait.low,b.gait[i].low,t);
            gait.tuck=std::lerp(gait.tuck,b.gait[i].tuck,t);
            for(int j=0;j<2;++j) {
                auto& x=gait.feet[j];
                const auto& y=b.gait[i].feet[j];
                x.sole=glm::mix(x.sole,y.sole,t);
                x.pitch=std::lerp(x.pitch,y.pitch,t);
                x.roll=std::lerp(x.roll,y.roll,t);
                x.phase=std::lerp(x.phase,y.phase,t);
            }
        }
        v.recall[i].age=std::lerp(a.recall[i].age,b.recall[i].age,t);
        if(std::abs(a.reach[i]-b.reach[i])<.1f)v.reach[i]=std::lerp(a.reach[i],b.reach[i],t);
    }
    v.seconds=std::lerp(a.seconds,b.seconds,t);
    v.eye=glm::mix(a.eye,b.eye,t);
    v.yaw=angle(a.yaw,b.yaw);v.pitch=std::lerp(a.pitch,b.pitch,t);
    v.stride=angle(a.stride,b.stride);v.localStride=angle(a.localStride,b.localStride);
    v.match.water=std::lerp(a.match.water,b.match.water,t);
    v.contactReach=std::lerp(a.contactReach,b.contactReach,t);
    v.focusLight=std::lerp(a.focusLight,b.focusLight,t);
    v.finishAge=std::lerp(a.finishAge,b.finishAge,t);
    v.remoteAim=std::lerp(a.remoteAim,b.remoteAim,t);
    v.localAim=std::lerp(a.localAim,b.localAim,t);
    v.remoteLow=std::lerp(a.remoteLow,b.remoteLow,t);
    v.localLow=std::lerp(a.localLow,b.localLow,t);
    return v;
}
struct Sdl {
    SDL_Window* window{};
    Sdl(){ if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS))throw std::runtime_error(SDL_GetError()); }
    ~Sdl() {if(window)SDL_DestroyWindow(window);SDL_Quit();}
};
void pilotInput(Play& game,PracticePilot& pilot,const World& w,const View& view,Input& input) {
    if(!game.connected())return;
    input=pilot.samplePredicted(w,game.confirmed(),game.player(),game.localMotion());
    input.viewTick=game.confirmed().tick;
    game.turn(std::remainder(input.yaw-view.yaw,6.2831853f)/.00204f,(view.pitch-input.pitch)/.00204f);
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
        pilotInput(game,pilot,w,view,input);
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
int run(const Options& opt) {
    if(opt.help){
        std::cout<<"Hunters Wake  /  Undertow\n"
            "  --practice (default) [--record match.jsonl] | --join [--port N] [--impaired]\n"
            "  --view low|high|quay|pier|strand|tunnel|bridge|roost|cyborg|alien|kestrel|mantle|encounter|overlook|portrait|carapace|claws|pack|cell|run|run-alien|crouch|crouch-alien|focus|shelter|stairs|bay|beacon|guide|guide-alien\n"
            "         temple|nape|crest|gills|profile|profile-alien|back|back-alien|sensor|sensor-front|sensor-left\n"
            "         front|front-alien|jacket|face|blink|boots|chest-alien|stride-alien\n"
            "  --role kestrel|mantle --difficulty relaxed|standard|veteran --seed N  Practice settings\n"
            "  --gallery folder --view A --view B  Batch live Vulkan views in one session\n"
            "  --replay input.jsonl [--seat 0|1]  Show the last tick from either seat\n"
            "  --gallery folder --replay input.jsonl --tick N [--tick M ...]  Ordered poses\n"
            "  --camera first|rear|front|left|right  Offline replay camera\n"
            "  --motion --replay FILE --from-tick N --frames N  Play a timed segment\n"
            "  --metrics  Print a local timing report. --probe --join --frames N runs without a GPU.\n"
            "  --width W --height H --fps N --no-vsync --no-taa --silent --hud --stats\n"
            "  --listen file.wav --replay input.jsonl [--seat 0|1] [--from-tick N]  Offline stereo mix\n"
            "  --audio-devices  List playback devices. --audio-device N routes this player even in the background.\n"
            "  --pad N  controller number 1 to 8, 0 disables. Duel assigns the first pad to the right window.\n"
            "  --capture file.png --frames N --hidden --bot --side left|right\n"
            "H toggles senses. F1 shows controls. F3 toggles metrics. F11 toggles fullscreen.\n";
        return 0;
    }
    if(opt.listDevices){printAudioDevices();return 0;}
    auto world=readWorld(opt.map);
    if(!opt.listen.empty()) {
        if(opt.replay.empty() || opt.listen.extension()!=L".wav")
            throw std::runtime_error("Use --listen file.wav with --replay commands.jsonl");
        renderAudio(world,opt.map.parent_path(),opt.replay,opt.listen,opt.seat,opt.fromTick);
        return 0;
    }
    if(opt.probe)return probe(opt,world);
    const bool inspect=!opt.shot.empty()||!opt.replay.empty();
    View view{};
    auto scene=readScene(opt.map,world.fingerprint);
    const auto rigs=scene.bind;
    std::vector<View> timeline;
    if(!opt.replay.empty()){timeline=replayViews(world,opt,rigs);view=timeline.front();}
    else if(inspect)view=stationStudy(world,opt.shot);
    if(!opt.side.empty() && opt.pad>=0) SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    Sdl sdl;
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
    if(!opt.hidden) SDL_ShowWindow(win);
    Telemetry metrics;
    Renderer renderer(win,opt.map.parent_path(),scene,world,opt.vsync,opt.metrics?&metrics:nullptr);
    scene={};
    Sound audio(world,opt.map.parent_path(),!opt.silent&&!inspect&&(!opt.hidden||opt.audioDevice>=0),opt.audioDevice);
    PracticeServer server;
    PracticePilot pilot;
    std::unique_ptr<Play> game;
    if(!inspect) {
        if(!opt.join)server.start(opt);
        game=std::make_unique<Play>(world,opt.network,opt.metrics?&metrics:nullptr);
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
    std::vector<float> intervals;
    int frame=0;
    int lastRole=-1;
    std::string lastSenses;
    bool padPreferred=opt.side==L"right";
    auto start=Clock::now(),last=start,next=start;
    float smooth=.01667f;
    fs::path screenshot;
    while(running) {
        auto now=Clock::now();
        const float delta=std::chrono::duration<float>(now-last).count();last=now;
        if(frame>5 && delta>.0001 && intervals.size()<100000)intervals.push_back(delta*1000.f);
        smooth=std::lerp(smooth,std::min(.25f,delta),.08f);
        if(opt.motion) {
            view=playback(timeline,frame,opt.fps);
            view.hud=opt.hud;view.debug=opt.stats;
        }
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
                padPreferred=false;
                if(!captureMouse&&event.button.button==SDL_BUTTON_LEFT)lock(true);
                break;
            case SDL_EVENT_MOUSE_MOTION:
                if(captureMouse && (event.motion.xrel || event.motion.yrel))padPreferred=false;
                if(game&&captureMouse&&!view.help)
                    game->turn(event.motion.xrel*view.sensitivity,
                        event.motion.yrel*view.sensitivity*(view.invert?-1.f:1.f));
                break;
            case SDL_EVENT_KEY_DOWN:
                if(event.key.repeat)break;
                padPreferred=false;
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
            if(focused&&!view.help) {
                settings.held(keys,input);
                if(captureMouse&&(SDL_GetMouseState(nullptr,nullptr)&SDL_BUTTON_LMASK))input.buttons|=Focus;
            }
            const auto pad=controller.read(delta,view.help);
            const bool available=controller.connected() && (focused||!opt.side.empty());
            if(available && pad.active())padPreferred=true;
            view.pad=padPreferred && available;
            if(available) {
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
            if(view.help)input={};
            if(opt.pilot)pilotInput(*game,pilot,world,view,input);
            game->update(delta,input,view);
            advanceStride(view,rigs,world,std::clamp(delta,.0f,.125f));
            const int title=int(view.match.players[view.seat].role)+2*int(view.pad);
            if(view.connected && (lastRole!=title || lastSenses!=view.keys[9])){
                lastRole=title;lastSenses=view.keys[9];
                const std::string caption=std::string("Hunters Wake  /  ")+(title%2?"Mantle":"Kestrel")+
                    (view.pad?"   |   Start  Guide    Back  Senses":"   |   F1  Guide    "+view.keys[9]+"  Senses");
                SDL_SetWindowTitle(win,caption.c_str());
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
            audio.update(view,!opt.hidden&&(focused||opt.audioDevice>=0));
        }
        if(!opt.gallery.empty()){
            const auto& study=opt.studies[frame/4];
            if(frame%4==0) {
                view=opt.ticks.empty()?stationStudy(world,study):timeline[frame/4];
                view.hud=opt.hud;view.debug=opt.stats;
            }
            if(frame%4==3)screenshot=opt.gallery/(study+L".png");
        }
        if(opt.frames && frame+1==opt.frames && !opt.capture.empty())screenshot=opt.capture;
        view.temporal=opt.temporal;
        view.still=inspect&&!opt.motion;
        view.cameraCut=frame==0 || (!opt.gallery.empty() && frame%4==0);
        if(renderer.present(view,screenshot)) {
            ++frame;screenshot.clear();
            if(opt.frames && frame>=opt.frames) break;
        } else {SDL_Delay(15);}
        if(opt.frames && Clock::now()-start>std::chrono::seconds(opt.frames/10+20))
            throw std::runtime_error("Capture exceeded its frame timeout");
        const int cap=(!focused&&!opt.hidden&&!inspect&&!view.pad&&opt.audioDevice<0)?std::min(30,opt.fps):opt.fps;
        next+=std::chrono::nanoseconds(1000000000ll/cap);
        now=Clock::now();
        if(next>now) SDL_DelayPrecise(std::chrono::duration_cast<std::chrono::nanoseconds>(next-now).count());
        else if(next+60ms<now)next=now;
    }
    renderer.finishCaptures();
    if(opt.metrics && (game || opt.motion)) {
        if(opt.motion) {
            metrics.seat=opt.seat;metrics.replay=true;
            metrics.firstTick=opt.fromTick;metrics.lastTick=view.match.tick;
            metrics.round=view.match.round;
            metrics.water=view.match.water;
        }
        metrics.interval.assign(intervals.begin(),intervals.end());
        metrics.print(true,opt.fps);
    }
    if(!intervals.empty()){
        std::sort(intervals.begin(),intervals.end());
        std::cout<<"Frame intervals (ms) / n "<<intervals.size()<<" / median "<<intervals[intervals.size()/2]
                 <<" / p99 "<<intervals[std::size_t(std::ceil(.99*intervals.size()))-1]<<" / max "<<intervals.back()<<std::endl;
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
