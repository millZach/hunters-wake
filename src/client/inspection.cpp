#include "inspection.hpp"
#include "woodland.hpp"
#include "frame_wait.hpp"
#include "audio.hpp"
#include "motion.hpp"
#include "telemetry.hpp"
#include "undertow/session.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <thread>

namespace fs=std::filesystem;
namespace undertow {
Options::Options(int argc,fs::path::value_type** argv,const fs::path& bin)
    :map(bin/"data"/"station.utw") {
    setup=argc==1;
    std::wstring first=L"kestrel",second;
    bool choseHunter=false;
    for(int i=1;i<argc;++i) {
        const auto a=fs::path(argv[i]).wstring();
        auto argument=[&]() -> fs::path {
            if(++i>=argc)throw std::runtime_error("Missing option value");return argv[i];
        };
        auto value=[&](){return argument().wstring();};
        auto number=[&](int lo,int hi) {
            auto s=value();std::size_t consumed=0;
            int x=std::stoi(s,&consumed);
            if(consumed!=s.size()||x<lo||x>hi) throw std::runtime_error("Option out of range");
            return x;
        };
        if(a==L"--map")map=fs::absolute(argument());
        else if(a==L"--island")island=true;
        else if(a==L"--setup")setup=true;
        else if(a==L"--duel-setup")setup=localDuel=true;
        else if(a==L"--join")join=true;
        else if(a==L"--port")network.port=std::uint16_t(number(1,65535));
        else if(a==L"--impaired")network.impaired=true;
        else if(a==L"--practice")join=false;
        else if(a==L"--role"){first=value();choseHunter=true;}
        else if(a==L"--opponent"){second=value();choseHunter=true;}
        else if(a==L"--difficulty") {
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
        else if(a==L"--at-ms")studyTime=number(0,3600000);
        else if(a==L"--tick")ticks.push_back(number(1,10000000));
        else if(a==L"--view"){shot=value();studies.push_back(shot);}
        else if(a==L"--gallery")gallery=fs::absolute(argument());
        else if(a==L"--replay")replay=fs::absolute(argument());
        else if(a==L"--record")recording=fs::absolute(argument());
        else if(a==L"--seat")seat=number(0,1);
        else if(a==L"--listen")listen=fs::absolute(argument());
        else if(a==L"--from-tick")fromTick=number(0,10000000);
        else if(a==L"--capture")capture=fs::absolute(argument());
        else if(a==L"--side")side=value();
        else if(a==L"--hud")hud=true;
        else if(a==L"--captions")captions=true;
        else if(a==L"--stats")stats=true;
        else if(a==L"--camera")camera=value();
        else if(a==L"--motion")motion=true;
        else if(a==L"--probe")probe=true;
        else if(a==L"--metrics")metrics=true;
        else if(a==L"--no-vsync")vsync=false;
        else if(a==L"--no-taa")temporal=false;
        else if(a==L"--pad")pad=number(0,8)-1;
        else if(a==L"--audio-devices")listDevices=true;
        else if(a==L"--speakers")speakers=true;
        else if(a==L"--audio-device")audioDevice=number(0,65535);
        else if(a==L"--silent")silent=true;
        else if(a==L"--offscreen")offscreen=true;
        else if(a==L"--hidden")hidden=true;
        else if(a==L"--bot")pilot=true;
        else if(a==L"--help"||a==L"-h")help=true;
        else throw std::runtime_error("Unknown option. Run HuntersWake --help.");
    }
#ifdef UNDERTOW_NO_WINDOW
    offscreen=true;
#endif
    if(camera!=L"first" && (replay.empty() || hud || captions || !listen.empty() ||
       (camera!=L"front"&&camera!=L"rear"&&camera!=L"left"&&camera!=L"right")))
        throw std::runtime_error("Use --camera first|front|rear|left|right with a replay without HUD or captions");
    if(studyTime>=0&&(shot.empty()||!replay.empty()||join||probe||!recording.empty()))
        throw std::runtime_error("Use --at-ms with named views only");
    if(motion&&!shot.empty()) {
        if(!frames||fromTick||!gallery.empty()||!ticks.empty()||!replay.empty()||
           studies.size()>24||frames<int(studies.size())||probe||join||!listen.empty()||!recording.empty())
            throw std::runtime_error("Use --motion with 1..24 named views and at least one frame per view");
    } else if(motion) {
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
    if(offscreen&&!help) {
        if(join||probe||pilot||listDevices||pad!=-2||!side.empty()||!recording.empty()||
           audioDevice>=0||network.impaired||(shot.empty()&&replay.empty()))
            throw std::runtime_error("--offscreen requires --view or --replay without live play options");
        if(listen.empty()&&!frames)
            throw std::runtime_error("Use --offscreen with --capture, --gallery or a frame limit");
        if(!listen.empty()&&(frames||!capture.empty()||!gallery.empty()))
            throw std::runtime_error("Choose either a WAV or images for each run");
    }
    if(setup) {
        if(join||pilot||hidden||frames||!side.empty()||!replay.empty()||!shot.empty()||!listen.empty()||offscreen||probe)
            throw std::runtime_error("Open --setup without a replay, connection or automated run");
        island=true;
        if(!choseHunter) {
            first=L"rook";second=L"sail";
        }
    }
    if(pad==-2)pad=side==L"left"?-1:0;
    network.select(first,second);
    network.practice=!join;
}

namespace {
View stationStudy(const World& w,std::wstring_view name,const std::array<BindPose,2>& rigs) {
    View v{};v.match=newMatch(w);v.connected=true;v.showRemote=false;v.seconds=7.125f;
    auto& m=v.match;
    m.phase=Phase::Prepare;m.remaining=prepareTime(w);
    for(auto& p:m.players)p.active=true;
    v.eye={-3,eyeStanding,16};v.pitch=.073f;
    const bool gloam=name==L"gloam"||name==L"gloam-front"||name==L"gloam-side"||
                     name==L"gloam-top"||name==L"gloam-head"||name==L"gloam-stride"||
                     name==L"gloam-warn"||name==L"gloam-hide";
    const bool ratchet=name==L"ratchet"||name==L"ratchet-front"||name==L"ratchet-side"||
                       name==L"ratchet-top"||name==L"ratchet-head"||name==L"ratchet-stride"||name==L"ratchet-warn";
    if(w.land && (gloam || ratchet || name==L"south" || name==L"north" || name==L"valley" || name==L"river" ||
                  name==L"wood" || name==L"rise" || name==L"island" || name==L"camp" || name==L"camp-north" || name==L"bower" ||
                  name==L"shorebear" || name==L"bear-bank" || name==L"bear-warning" || name==L"bear-head" ||
                  name==L"bear-step" || name==L"wood-bundle" || name==L"timber" || name==L"hidden" ||
                  name==L"blending" || name==L"hidden-near" || name==L"kit" || name==L"kit-alien" ||
                  name==L"bond" || name==L"bond-alien" || name==L"bond-locked" ||
                  name==L"waterfall" || name==L"lip" || name==L"gorge" || name==L"spray" ||
                  name==L"surf" || name==L"inlet" || name==L"foreshore" || name==L"shallows" ||
                  name==L"ford" || name==L"riffle" || name==L"plunge" || name==L"outflow" ||
                  name==L"narrows" || name==L"moss" || name==L"fork" || name==L"ravine" ||
                  name==L"divide" || name==L"cascade" || name==L"creek" || name==L"upland" || name==L"ridge" ||
                  name==L"causeway" || name==L"aisle" || name==L"pool" || name==L"overlook" ||
                  name==L"rainbreak" || name==L"fieldcraft")) {
        const bool north=name==L"north" || name==L"camp-north" || name==L"bower";
        auto stance=[&](float x,float z,float dy,float turn,float angle,float lens) {
            v.eye={x,w.land->elevation(x,z)+dy,z};v.yaw=turn;v.pitch=angle;v.fov=lens;
        };
        const auto& spawn=w.spawns[north];
        v.seat=int(north);
        stance(spawn.feet.x,spawn.feet.z,eyeStanding,spawn.yaw,-.173f,70.f);
        if(name.starts_with(L"camp")) {
            const float s=north?-1.f:1.f;
            stance(spawn.feet.x-3.17f*s,spawn.feet.z-2.2f*s,1.36f,north?-.49f:2.65f,
                   north?.019f:-.057f,north?51.f:48.f);
        } else if(name==L"bower") {
            stance(spawn.feet.x-4.6f,spawn.feet.z+1.8f,4.19f,.716f,-.35f,40.f);
        } else if(name==L"wood")stance(-54.6f,252,1.62f,.613f,-.031f,63);
        else if(name==L"river")stance(27,123,1.94f,-.33f,-.098f,63);
        else if(name==L"waterfall")stance(-85.58f,72.46f,eyeStanding,-1.572f,.599f,69);
        else if(name==L"lip"){v.eye={-128.f,99.41f,83.29f};v.yaw=-1.035f;v.pitch=-.793f;v.fov=67;}
        else if(name==L"gorge"){v.eye={-106.47f,65.46f,97.44f};v.yaw=-.833f;v.pitch=-.016f;v.fov=75;}
        else if(name==L"spray")stance(-119.4f,67.49f,eyeStanding,-2.52f,.145f,69);
        else if(name==L"surf")stance(191.65f,294.78f,eyeStanding,.916f,-.212f,65);
        else if(name==L"inlet")stance(199.57f,149.83f,eyeStanding,1.073f,-.19f,63);
        else if(name==L"foreshore")stance(-242.215f,-171.95f,eyeStanding,-2.788f,-.318f,65);
        else if(name==L"shallows")stance(21.05f,125.43f,eyeStanding,.424f,-.459f,61);
        else if(name==L"ford")stance(21.192f,81.18f,eyeStanding,-1.176f,-.071f,69);
        else if(name==L"riffle")stance(-18.18f,66.562f,eyeStanding,-1.17f,-.151f,61);
        else if(name==L"plunge")stance(-111.25f,77.15f,eyeStanding,-1.247f,.084f,66);
        else if(name==L"outflow")stance(42.63f,78.39f,eyeStanding,-1.579f,.061f,63);
        else if(name==L"divide")stance(20,72,37.4f,-1.571f,.222f,54);
        else if(name==L"ridge")stance(162,233,118.f,-1.006f,-.206f,45);
        else if(name==L"cascade")stance(-98.7f,73.4f,eyeStanding,-1.498f,.668f,83);
        else if(name==L"creek")stance(-25,61.7f,eyeStanding,-1.667f,.265f,72);
        else if(name==L"fork")stance(-35,59.0f,eyeStanding,-1.704f,.19f,78);
        else if(name==L"ravine")stance(-55,74.5f,eyeStanding,-1.538f,.32f,74);
        else if(name==L"moss")stance(-15,60.7f,eyeStanding,-1.667f,.229f,72);
        else if(name==L"narrows")stance(-75,75,eyeStanding,-1.518f,.341f,78);
        else if(name==L"upland")stance(-24.f,154.f,9.2f,-.989f,.186f,55);
        else if(name==L"causeway")stance(-17.49f,6.58f,eyeStanding,-1.703f,.206f,61);
        else if(name==L"aisle")stance(-35.77f,8.57f,eyeStanding,-1.386f,.017f,64);
        else if(name==L"pool")stance(-46.51f,6.622f,eyeStanding,-1.495f,-.16f,75);
        else if(name==L"overlook")stance(-43.55f,6.285f,eyeStanding,1.77f,-.153f,70);
        else if(name==L"rise")stance(-152,82,23.5f,1.34f,-.307f,56);
        else if(name==L"valley")stance(70,207,54.6f,-.305f,-.25f,53);
        else if(name==L"island")stance(-344,277,432,.837f,-.855f,55);
        else if(name==L"wood-bundle") {
            const auto at=w.land->caches[0].feet;
            v.eye={at.x+1.308f,at.y+.588f,at.z+1.34f};
            v.yaw=-.773f;v.pitch=-.213f;v.fov=23.f;
            v.fNumber=4.4f;v.focusDistance=1.914f;
        } else if(gloam||ratchet) {
            auto& b=m.field.bears[ratchet?0:outerDens];
            const bool hide=name==L"gloam-hide";
            b.feet=hide?Vec3{-25.f,0,-57.f}:Vec3{-26.196f,0,-61.7441f};
            b.feet.y=w.land->elevation(b.feet.x,b.feet.z);
            if(hide)v.coats[0]=gloamCoat(*w.land,b,{},-1.f);
            b.yaw=0;
            const bool stepping=name==L"gloam-stride"||name==L"ratchet-stride";
            b.stride=stepping?.734f:ratchet?1.84f:4.672f;
            if(ratchet&&!stepping&&name!=L"ratchet-warn")b.rest=64;
            if(name==L"ratchet-warn")b.warn=20;
            if(name==L"gloam-warn")b.warn=16;
            auto look=[&](glm::vec3 offset,glm::vec3 target,float lens) {
                v.eye=xyz(b.feet)+offset;
                const auto d=target-offset;
                v.yaw=std::atan2(d.x,-d.z);
                v.pitch=std::atan2(d.y,std::hypot(d.x,d.z));
                v.fov=lens;v.focusDistance=glm::length(d);v.fNumber=6.4f;
            };
            if(name==L"ratchet-side")look({-5.32f,.875f,-.15f},{0,.54f,-.15f},21);
            else if(name==L"ratchet-top")look({.018f,6.1f,-.13f},{0,.52f,-.13f},21);
            else if(name==L"ratchet-front")look({0,.624f,-4.419f},{0,.548f,-.684f},23);
            else if(name==L"ratchet-head")look({.67f,.588f,-2.711f},{0,.55f,-1.225f},30);
            else if(name==L"ratchet-warn")look({1.234f,.612f,-2.853f},{0,.56f,-1.19f},29);
            else if(name==L"ratchet-stride")look({-4.42f,.97f,-1.836f},{0,.525f,-.184f},25);
            else if(ratchet)look({-2.65f,.798f,-3.37f},{0,.517f,-.295f},24);
            else if(name==L"gloam-side")look({5.77f,.65f,.364f},{0,.59f,.364f},24);
            else if(name==L"gloam-top")look({.025f,6.1f,.33f},{0,.51f,.33f},23);
            else if(name==L"gloam-front")look({0,.61f,-4.3f},{0,.56f,-.67f},22);
            else if(name==L"gloam-head")look({.236f,.754f,-2.67f},{.020f,.601f,-1.17f},23);
            else if(name==L"gloam-warn")look({.873f,.736f,-2.614f},{0,.713f,-1.07f},27);
            else if(name==L"gloam-stride")look({4.7f,.962f,-1.563f},{0,.516f,.203f},26);
            else if(hide)look({3.02f,.936f,-3.91f},{0,.568f,-.386f},24);
            else look({1.089f,.723f,-3.483f},{.018f,.536f,-.602f},28);
        } else if(name==L"shorebear" || name==L"bear-bank" || name==L"bear-warning" ||
                  name==L"bear-step" || name==L"bear-head") {
            auto& b=m.field.bears[0];
            v.shorebearStudy=true;
            bool bank=name==L"bear-bank";
            b.feet=bank?Vec3{21.33f,0,119.92f}:Vec3{-71,0,285};
            b.feet.y=w.land->elevation(b.feet.x,b.feet.z);
            b.yaw=bank?1.73f:2.18f;b.stride=2.06f;
            stance(b.feet.x+3.14f,b.feet.z+4.07f,1.016f,-.683f,-.061f,28);
            v.eye.y=b.feet.y+1.05f;
            v.focusDistance=4.83f;v.fNumber=2.84f;
            if(name==L"bear-step") {
                b.stride=.68f;b.yaw=.965f;v.fov=24.f;
            }
            if(name==L"bear-head"||name==L"bear-warning") {
                const bool warning=name==L"bear-warning";
                b.warn=warning?19:0;
                v.eye={b.feet.x+3.36f,b.feet.y+(warning?1.2f:.954f),b.feet.z+2.66f};
                v.yaw=-.866f;v.pitch=warning?-.044f:-.03f;v.fov=warning?18.f:12.f;
                v.fNumber=4.5f;v.focusDistance=3.138f;
            }
        } else if(name==L"timber"||name==L"hidden"||name==L"blending"||name==L"hidden-near") {
            const auto p=w.spawns[0].feet;
            auto& a=m.players[1];v.seat=0;
            v.showRemote=true;m.roster.sail=true;
            a.feet={p.x-4.7f,0,p.z-12.7f};
            a.feet.y=w.land->elevation(a.feet.x,a.feet.z);a.crouched=true;
            a.yaw=2.54f;a.pack.shade=name==L"timber"?0:name==L"blending"?52:98;
            v.remoteLow=1;
            if(name==L"hidden-near") {
                v.eye=xyz(a.feet)+glm::vec3(.85f,1.26f,2.64f);
                v.yaw=-.31f;v.pitch=-.18f;v.fov=39.f;
            }
            else stance(p.x-2.85f,p.z-6.50f,1.42f,-.29f,-.109f,35);
        }
        if(name==L"rainbreak"||name==L"fieldcraft") {
            const auto camp=w.spawns[0].feet;
            m.field.walls[0][0]={{camp.x-2.6f,camp.y,camp.z-.29f},true};
            m.field.rings[0][0]={{camp.x-.41f,camp.y,camp.z-1.84f},true};
            m.players[0].deployed=name==L"fieldcraft";
            m.players[0].shelter={camp.x+1.95f,camp.y,camp.z+.37f};
            stance(camp.x+1.7f,camp.z-4.87f,1.32f,-2.40f,-.119f,42);
            if(name==L"fieldcraft")stance(camp.x-4.07f,camp.z-7.7f,1.55f,2.66f,-.142f,51);
        }
        if(name==L"kit"||name==L"kit-alien"||name.starts_with(L"bond")) {
            v.seat=int(name.ends_with(L"-alien"));v.kit=true;
            v.recipe=name.starts_with(L"bond")?6:v.seat?5:0;
            m.roster={true,true};auto& player=m.players[v.seat];
            player.pack.goods={4,3,2};player.pack.health=69;
            if(name==L"bond-locked") {
                player.pack.bond=Bond::Power;
                player.pack.goods={4,1,0};
            }
            auto at=player.feet;
            stance(at.x,at.z,eyeStanding,player.yaw,-.065f,64);
        }
        m.water=.42f;
    } else if(name==L"low"||name==L"high"){
        v.eye={-4.20f,1.66f,19.68f};v.yaw=.055f;v.pitch=.056f;
    } else if(name==L"quay") {
        v.eye={7.20f,1.72f,18.66f};v.yaw=-.46f;v.pitch=.079f;v.fov=59.f;
    } else if(name==L"pier") {
        v.eye={-4.32f,1.57f,3.97f};v.yaw=-.418f;v.pitch=.104f;v.fov=64.f;
    } else if(name==L"strand") {
        v.eye={-5.908f,.917f,3.711f};v.yaw=.432f;v.pitch=-.396f;v.fov=52.f;
    } else if(name==L"tunnel") {
        v.eye={7.56f,1.54f,5.74f};v.yaw=-.039f;
    } else if(name==L"passage") {
        v.eye={6.144f,1.438f,1.407f};v.yaw=.413f;v.pitch=-.073f;v.fov=68.f;
    } else if(name==L"sluice") {
        v.eye={8.219f,1.651f,-7.738f};v.yaw=-2.948f;v.pitch=-.149f;v.fov=61.f;
    } else if(name==L"oculus") {
        v.eye={-45.93f,4.798f,6.31f};v.yaw=-1.627f;v.pitch=.138f;v.fov=69.f;
    } else if(name==L"roost") {
        v.eye={-14.42f,1.68f,4.86f};v.yaw=-1.651f;v.pitch=.237f;
    } else if(name==L"beacon"){
        v.eye=xyz(w.beacon)+glm::vec3(.15f,1.621f,3.47f);
        v.yaw=-.022f;v.pitch=-.48f;
        m.water=.75f;m.phase=Phase::Hunt;m.remaining=beaconTicks-7*tickRate;v.hunt=1;
        m.control={5*tickRate,2*tickRate};
    } else if(name==L"guide"||name==L"guide-alien"){
        v.help=true;v.practice=v.paused=name==L"guide";
        v.seat=name==L"guide"?0:1;v.eye={-4.2f,1.65f,19.65f};
    } else if(name==L"pumps") {
        v.eye={1.216f,5.156f,-1.06f};v.yaw=-1.198f;v.pitch=-.071f;v.fov=67.f;
    } else if(name==L"operations") {
        v.eye={2.268f,5.184f,-3.31f};v.yaw=1.994f;v.pitch=-.082f;v.fov=66.f;
    } else if(name==L"receiver") {
        v.eye={1.257f,4.665f,-.808f};v.yaw=.407f;v.pitch=-.692f;v.fov=54.f;
    } else if(name==L"quayside") {
        v.eye={-8.81f,1.731f,13.59f};v.yaw=.556f;v.pitch=.088f;v.fov=55.f;
    } else if(name==L"bridge") {
        v.eye={1.88f,5.20f,1.68f};v.yaw=-1.95f;v.pitch=-.145f;
    } else if(name==L"prism" || name==L"spur" || name==L"prism-first" || name==L"spur-first" ||
              name==L"orison" || name==L"undertide" || name==L"orison-first" || name==L"undertide-first") {
        const bool alien=name.starts_with(L"spur")||name.starts_with(L"undertide");
        const bool first=name.ends_with(L"-first");
        const int i=alien?1:0;
        m.players[i].pack.bond=(name.starts_with(L"orison")||name.starts_with(L"undertide"))?Bond::Power:Bond::None;
        v.seat=first?i:1-i;v.body=first;v.showRemote=!first;
        m.water=.745f;m.phase=Phase::Hunt;m.huntElapsed=1400;m.remaining=huntTicks-1400;v.hunt=1;
        auto& p=m.players[i];p.feet={-2.93f,0,7.82f};p.yaw=0.f;
        if(first) {
            v.eye=xyz(p.feet)+glm::vec3(0,eyeStanding,0);
            v.yaw=v.pitch=0;
        } else {
            v.remoteAim=alien?0.f:1.f;
            p.aiming=!alien;
            v.eye=xyz(p.feet)+(alien?glm::vec3(1.113f,1.485f,-.659f):glm::vec3(-1.147f,1.642f,-.775f));
            v.fov=alien?35.f:34.f;
            v.yaw=alien?-1.534f:1.793f;v.pitch=alien?-.106f:-.209f;
        }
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
    } else if(name==L"gate" || name==L"hall" || name==L"gate-sharp" || name==L"hall-sharp") {
        // Two portraits on the actual causeway. Only these study poses
        // change the direction of the head independently of the body.
        const bool alien=name.starts_with(L"hall");
        v.seat=alien?0:1;
        v.showRemote=true;
        auto& subject=m.players[1-v.seat];
        subject.feet=alien?Vec3{-45.40f,4.468f,6.25f}:Vec3{-32.97f,3.16f,8.71f};
        // Scenic masonry beyond the duel floor has no gameplay colliders.
        // Place the toes at the authored plinth height in local rig space.
        auto& stance=v.gait[1-v.seat];
        stance.active=stance.ready=true;
        stance.drive.rest=1.f;
        for(int foot=0;foot<2;++foot)
            stance.feet[foot].sole={rigs[alien?1:0][foot?20:16].x,0,alien?-.098f:-.052f};
        const float azimuth=alien?-.307f:.438f;
        const float c=std::cos(azimuth),s=std::sin(azimuth);
        subject.yaw=azimuth+(alien?.734f:4.036f);
        subject.pitch=alien?-.086f:-.199f;
        v.glance=alien?-.451f:1.486f;
        const auto offset=alien?glm::vec3(1.52f,1.607f,-.137f):glm::vec3(1.361f,1.573f,.145f);
        v.eye=xyz(subject.feet)+glm::vec3(c*offset.x-s*offset.z,offset.y,s*offset.x+c*offset.z);
        v.fov=alien?31.26f:16.57f;
        v.yaw=azimuth-1.57079633f;v.pitch=alien?-.108f:-.021f;
        if(!name.ends_with(L"-sharp")) {
            v.focusDistance=alien?1.302f:1.21f;
            v.fNumber=alien?3.2f:8.f;
        }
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
    } else if(name==L"temple" || name==L"nape" || name==L"crest" || name==L"gills" || name==L"blink-alien" ||
              name==L"profile" || name==L"profile-alien" || name==L"back" || name==L"back-alien") {
        const bool alien=name==L"gills" || name==L"crest" || name.ends_with(L"-alien");
        const bool full=name.starts_with(L"profile") || name.starts_with(L"back");
        v.seat=alien?0:1;
        v.showRemote=true;
        auto& subject=m.players[1-v.seat];
        subject.feet={-4.64f,0,8.38f};
        if(name==L"blink-alien")v.seconds=7.538f;
        subject.yaw=name.starts_with(L"back")?-1.57f:name.starts_with(L"profile")?0.f:
                    name==L"temple"?.81f:name==L"nape"?-1.232f:(name==L"crest"||name==L"blink-alien")?1.13f:.39f;
        subject.pitch=full?0.f:-.08f;
        v.eye=xyz(subject.feet)+glm::vec3(full?3.01f:alien?1.46f:1.14f,full?.962f:alien?1.648f:1.606f,full?0.f:alien?-.19f:-.092f);
        v.fov=full?39.f:alien?29.f:25.f;v.yaw=-1.57079633f;v.pitch=full?-.021f:-.057f;
    } else if(name==L"decoy" || name==L"decoy-alien") {
        auto& actor=m.players[name.ends_with(L"-alien")?1:0];
        actor.spare=Spare::Lure;actor.lure=lureTicks-lureDelay;actor.lureOrigin={-3.34f,0,8.37f};
        v.eye={-3.752f,.38f,8.969f};v.yaw=.607f;v.pitch=-.384f;v.fov=32.f;
    } else if(name==L"shelter" || name==L"shelter-alien") {
        auto& actor=m.players[name.ends_with(L"-alien")?1:0];
        actor.deployed=true;actor.shelter={-3.34f,0,8.37f};
        v.eye={-4.73f,1.238f,10.82f};v.yaw=.51f;v.pitch=-.12f;
    } else if(name==L"stairs") {
        v.eye={2.92f,2.36f,8.418f};v.yaw=-.38f;v.pitch=.041f;
    } else if(name==L"bay") {
        v.eye={-5.51f,1.44f,7.55f};v.yaw=-.806f;v.pitch=-.226f;
    } else if(name==L"cell"||name==L"spent") {
        if(name==L"spent")m.pickupOwner[0]=0;
        v.eye={-2.68f,.78f,11.94f};v.yaw=.57f;v.pitch=-.46f;
    } else if(name==L"latch"||name==L"latch-alien") {
        auto& actor=m.players[name.ends_with(L"-alien")?1:0];
        actor.deployed=true;actor.shelter={-3.34f,0,8.37f};
        v.eye={-3.783f,1.172f,9.471f};v.yaw=.558f;v.pitch=-.164f;v.fov=43.f;
    } else if(name==L"shelter-top"||name==L"shelter-top-alien") {
        auto& actor=m.players[name.ends_with(L"-alien")?1:0];
        actor.deployed=true;actor.shelter={-3.34f,0,8.37f};
        v.eye={-5.394f,2.508f,9.72f};v.yaw=.974f;v.pitch=-.53f;v.fov=49.f;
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
    } else if(name==L"meters"||name==L"meters-mid"||name==L"meters-high"||name==L"meters-east") {
        if(name==L"meters-east") {
            v.eye={17.061f,1.558f,-8.941f};v.yaw=-3.082f;
        } else {
            v.eye={-11.898f,1.582f,-13.866f};v.yaw=.033f;
        }
        v.fov=48.f;
        if(name==L"meters-high"||name==L"meters-mid") {
            m.huntElapsed=name==L"meters-high"?floodTicks:floodTicks/2;
            m.water=-.25f+float(m.huntElapsed)/floodTicks;
            m.phase=Phase::Hunt;m.remaining=huntTicks-m.huntElapsed;v.hunt=1;
        }
    } else if(name==L"switchgear") {
        v.eye={-10.56f,1.583f,-13.318f};v.yaw=-.742f;v.pitch=-.236f;v.fov=54.f;
    } else if(name==L"salvage") {
        v.eye={-12.763f,1.425f,13.02f};v.yaw=.497f;v.pitch=-.126f;v.fov=56.f;
    } else if(name==L"roofline") {
        v.eye={1.14f,8.355f,9.6f};v.yaw=-.601f;v.pitch=-.163f;v.fov=44.f;
    } else if(name==L"weather") {
        v.eye={4.87f,6.582f,5.73f};v.yaw=.563f;v.pitch=-.019f;v.fov=43.f;
    } else if(name==L"inlet") {
        v.eye={-2.69f,5.274f,-5.411f};v.yaw=-2.309f;v.pitch=.034f;v.fov=61.f;
    } else if(name==L"grove") {
        v.eye={12.85f,5.294f,-5.756f};v.yaw=.984f;v.pitch=.324f;v.fov=42.f;
    } else if(name==L"apron") {
        v.eye={-11.648f,1.356f,15.392f};v.yaw=-.937f;v.pitch=-.491f;v.fov=57.f;
    } else if(name==L"overlook") {
        v.eye={-27,18,31};v.yaw=.708f;v.pitch=-.358f;
    } else throw std::runtime_error("Unknown view. Run HuntersWake --help for the list.");
    if(name==L"pumps"||name==L"operations"||name==L"receiver"||name==L"quayside"||
       name==L"high"||name==L"quay"||name==L"tunnel"||name==L"passage"||name==L"bridge") {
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
    Sound listener(w);
    v.captions=opt.captions;
    auto capture=[&](const Match& m) {
        v.match=m;
        v.seconds=m.tick*dt;
        const auto& me=m.players[v.seat];
        const auto& other=m.players[1-v.seat];
        v.eye=xyz(bodyOrigin(me))+glm::vec3(0,glm::mix(eyeStanding,eyeLow,v.localLow),0);
        v.yaw=me.yaw;v.pitch=me.pitch+resultPitch(m,v.seat,me.pitch,v.finishAge);
        v.hunt=(m.phase==Phase::Hunt||m.phase==Phase::Result)?1.f:0.f;
        v.remoteSpeed=std::min(1.f,std::hypot(other.velocity.x,other.velocity.z)*.25f);
        Vec3 position;
        v.placeable=canPlace(w,m,v.seat,position);
        v.nearby=nearbyPickup(w,m,v.seat)>=0;
        v.canFit=canFitSeals(w,m,v.seat);
        views.push_back(v);
        orbit(views.back(),w,opt.camera);
        if(!opt.motion)std::cout<<"Replay / seat "<<v.seat<<" / tick "<<m.tick<<" / round "<<m.round<<std::endl;
    };
    session.onTick=[&](const Match& m) {
        if(v.match.round!=m.round || v.match.tick>=m.tick) {
            v.localStride=v.stride=v.localLow=v.remoteLow=v.localAim=v.remoteAim=0;
            v.hands={};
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
        v.localAim=sensorLift(v.localAim,me.aiming,dt);
        v.magnification=std::lerp(v.magnification,me.pack.scoped?1.f:0.f,1.f-std::exp(-21.f*dt));
        v.remoteAim=sensorLift(v.remoteAim,other.aiming,dt);
        v.match=m;
        if(v.captions) {
            v.yaw=me.yaw;
            listener.update(v,false);
        }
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
    v.magnification=std::lerp(a.magnification,b.magnification,t);
    if(v.match.wild)for(unsigned j=0;j<herdSize;++j) {
        auto& q=v.match.field.bears[j];const auto& next=b.match.field.bears[j];
        q.feet=vec(q.feet,next.feet);q.yaw=angle(q.yaw,next.yaw);q.stride=angle(q.stride,next.stride);
        if(isGloam(j)) {
            const auto i=j-outerDens;
            v.coats[i]=glm::mix(a.coats[i],b.coats[i],t);
        }
    }
    for(int i=0;i<2;++i) {
        auto& p=v.match.players[i];
        const auto& q=b.match.players[i];
        p.feet=vec(p.feet,q.feet);p.velocity=vec(p.velocity,q.velocity);
        p.yaw=angle(p.yaw,q.yaw);p.pitch=std::lerp(p.pitch,q.pitch,t);
        p.focus=std::lerp(p.focus,q.focus,t);
        auto& gait=v.gait[i];
        gait.drive=b.gait[i].drive;
        gait.drive.easeFrom(a.gait[i].drive,t);
        gait.guard=std::lerp(a.gait[i].guard,b.gait[i].guard,t);
        gait.reaction=std::lerp(a.gait[i].reaction,b.gait[i].reaction,t);
        if(gait.ready&&b.gait[i].ready) {
            gait.low=std::lerp(gait.low,b.gait[i].low,t);
            gait.load=std::lerp(gait.load,b.gait[i].load,t);
            gait.tuck=std::lerp(gait.tuck,b.gait[i].tuck,t);
            gait.armRoom=std::lerp(gait.armRoom,b.gait[i].armRoom,t);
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
        for(auto member:{&PoseFrame::Handling::collect,&PoseFrame::Handling::place,&PoseFrame::Handling::drop,
                         &PoseFrame::Handling::protectedFor,&PoseFrame::Handling::veilFor,&PoseFrame::Handling::swipeFor}) {
            const float f=a.hands[i].*member,g=b.hands[i].*member;
            if(f>=g)v.hands[i].*member=std::lerp(f,g,t);
        }
    }
    for(std::size_t i=0;i<v.returning.size();++i)
        if(a.returning[i]>=b.returning[i])v.returning[i]=std::lerp(a.returning[i],b.returning[i],t);
    v.seconds=std::lerp(a.seconds,b.seconds,t);
    v.eye=glm::mix(a.eye,b.eye,t);
    v.yaw=angle(a.yaw,b.yaw);v.pitch=std::lerp(a.pitch,b.pitch,t);
    v.stride=angle(a.stride,b.stride);v.localStride=angle(a.localStride,b.localStride);
    v.match.water=std::lerp(a.match.water,b.match.water,t);
    v.contactReach=std::lerp(a.contactReach,b.contactReach,t);
    v.focusLight=std::lerp(a.focusLight,b.focusLight,t);
    v.tracing=std::lerp(a.tracing,b.tracing,t);
    v.finishAge=std::lerp(a.finishAge,b.finishAge,t);
    v.remoteAim=std::lerp(a.remoteAim,b.remoteAim,t);
    v.localAim=std::lerp(a.localAim,b.localAim,t);
    v.remoteLow=std::lerp(a.remoteLow,b.remoteLow,t);
    v.localLow=std::lerp(a.localLow,b.localLow,t);
    return v;
}
} // namespace

Inspection::Inspection(const Options& options,const World& w,const std::array<BindPose,2>& rigs,View& view)
    :opt(options),world(w),rigs(rigs) {
    if(!opt.replay.empty()) {
        timeline=replayViews(world,opt,rigs);
        view=timeline.front();
    } else if(opt.motion) {
        for(const auto& name:opt.studies)timeline.push_back(stationStudy(world,name,rigs));
        view=timeline.front();
    } else if(!opt.shot.empty())view=stationStudy(world,opt.shot,rigs);
    view.hud=opt.hud;view.debug=opt.stats;
}
void Inspection::begin(View& view,int frame) const {
    if(opt.motion&&!opt.shot.empty()) {
        if(cut(frame)) {
            view=timeline[frame*timeline.size()/opt.frames];
            view.hud=opt.hud;view.debug=opt.stats;
        }
        view.seconds=(opt.studyTime>=0?opt.studyTime*.001f:7.125f)+float(frame)/opt.fps;
    } else if(opt.motion) {
        view=playback(timeline,frame,opt.fps);
        view.hud=opt.hud;view.debug=opt.stats;
    }
}
void Inspection::prepare(View& view,int frame,fs::path& screenshot) const {
    if(!opt.gallery.empty()){
        const auto& study=opt.studies[frame/4];
        if(frame%4==0) {
            view=opt.ticks.empty()?stationStudy(world,study,rigs):timeline[frame/4];
            view.hud=opt.hud;view.debug=opt.stats;
        }
        if(frame%4==3)screenshot=opt.gallery/(study+L".png");
    }
    if(opt.frames && frame+1==opt.frames && !opt.capture.empty())screenshot=opt.capture;
    if(!opt.shot.empty())view.match.roster=opt.network.roster;
    if(opt.studyTime>=0&&!opt.motion)view.seconds=opt.studyTime*.001f;
    if(world.land&&!opt.shot.empty()&&!opt.studies.empty()) {
        const auto index=opt.motion?frame*timeline.size()/opt.frames:
                         !opt.gallery.empty()?std::size_t(frame/4):0;
        const auto& study=opt.studies[index];
        const bool ratchet=study==L"ratchet-stride"||study==L"ratchet-warn";
        if(study==L"gloam-hide" && view.seconds>7.125f) {
            // Hold camera, light and animal fixed while the call breaks
            // camouflage. Seeking in this study uses the live fade curve.
            auto alert=view.match.field.bears[outerDens];
            const auto atRest=gloamCoat(*world.land,alert,{},-1.f);
            alert.target=0;
            view.coats[0]=gloamCoat(*world.land,alert,atRest,view.seconds-7.125f);
        } else if(study==L"gloam-stride"||study==L"ratchet-stride") {
            // Track one patrol at its real speed and stride length. Always
            // start at the same coordinates when seeking between captures.
            auto& b=view.match.field.bears[ratchet?0:outerDens];
            const float travel=std::clamp((view.seconds-7.125f)*1.32f,-2.1f,2.1f);
            b.feet.z=-61.7441f-travel;
            b.feet.y=world.land->elevation(b.feet.x,b.feet.z);
            b.stride=.734f+predatorStride(b.target)*travel;
            view.eye.z=b.feet.z-(ratchet?1.836f:1.563f);
            view.eye.y=b.feet.y+(ratchet?.97f:.962f);
        } else if((study==L"gloam-warn"||study==L"ratchet-warn")&&(opt.studyTime>=0||opt.motion)) {
            auto& b=view.match.field.bears[ratchet?0:outerDens];
            const int elapsed=int(std::lround((view.seconds-7.125f)*60.f));
            const int middle=ratchet?20:16;
            b.warn=std::uint8_t(std::clamp(middle-elapsed,0,2*middle));
            b.rest=std::uint8_t(elapsed>=middle?std::max(0,81+middle-elapsed):0);
        }
    }
    view.temporal=opt.temporal;
    view.still=(!opt.shot.empty()||!opt.replay.empty())&&!opt.motion;
    view.cameraCut=frame==0 || (!opt.gallery.empty() && frame%4==0) ||
                   (opt.motion&&!opt.shot.empty()&&cut(frame));
}
void Inspection::report(Telemetry& metrics,const View& view) const {
    if(opt.motion&&!opt.shot.empty()) {
        metrics.print(true,opt.fps,timeline.size()==1?fs::path(opt.shot).string():"tour");
        return;
    }
    if(opt.motion) {
        metrics.seat=opt.seat;metrics.replay=true;
        metrics.firstTick=opt.fromTick;metrics.lastTick=view.match.tick;
        metrics.round=view.match.round;
        metrics.water=view.match.water;
    }
    metrics.print(true,opt.fps);
}

int inspectOffscreen(const Options& opt,const World& world) {
    if(!opt.listen.empty()) {
        if((opt.replay.empty()&&opt.studies.empty())||opt.listen.extension()!=L".wav"||
           opt.studies.size()>24||(!opt.studies.empty()&&(opt.fromTick||opt.seat||opt.studyTime>=0)))
            throw std::runtime_error("Use --listen file.wav with a replay or 1..24 named views");
        std::vector<View> views;
        if(!opt.studies.empty()) {
            const auto rigs=readScene(opt.map,world.fingerprint).bind;
            for(const auto& name:opt.studies)views.push_back(stationStudy(world,name,rigs));
        }
        renderAudio(world,opt.map.parent_path(),opt.replay,opt.listen,opt.seat,opt.fromTick,opt.speakers,views);
        return 0;
    }
    using Clock=std::chrono::steady_clock;
    View view{};
    auto scene=readScene(opt.map,world.fingerprint);
    woodland::survey(scene,world);
    Inspection inspection(opt,world,scene.bind,view);
    Telemetry metrics;
    Renderer renderer(nullptr,opt.map.parent_path(),scene,world,false,opt.metrics?&metrics:nullptr,opt.width,opt.height);
    scene={};
    float smooth=.01667f;
    FrameWait wait;
    auto last=Clock::now(),next=last;
    for(int frame=0;frame<opt.frames;++frame) {
        const auto now=Clock::now();
        const float delta=std::chrono::duration<float>(now-last).count();last=now;
        const bool measure=frame>5 && delta>.0001f;
        if(opt.metrics)metrics.startFrame(now,next,measure);
        if(measure)metrics.interval.push_back(delta*1000.f);
        smooth=std::lerp(smooth,std::min(.25f,delta),.08f);
        inspection.begin(view,frame);
        view.frameMs=smooth*1000;view.avgHz=1.f/std::max(smooth,.0001f);
        fs::path screenshot;
        inspection.prepare(view,frame,screenshot);
        if(!renderer.present(view,screenshot))throw std::runtime_error("Offscreen frame unavailable");
        if(opt.motion && frame+1<opt.frames) {
            next=FrameWait::nextDeadline(next,now,opt.fps);
            wait.until(next);
        }
    }
    renderer.finishCaptures();
    if(opt.metrics&&opt.motion)inspection.report(metrics,view);
    return 0;
}
} // namespace undertow
