#include "undertow/network.hpp"
#include "../src/network/wire.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <chrono>
#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <thread>

namespace {
using namespace undertow;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
namespace fs = std::filesystem;

void require(bool ok, const std::string& why) {
    if (!ok) throw std::runtime_error(why);
}

void checkWire() {
    Match m;
    m.players[0].active = m.players[1].active = true;
    m.players[1].role = Role::Alien;
    m.players[0].carrying = true;
    m.players[1].deployed = m.players[1].splashing = true;
    m.players[1].ack = 34;
    m.score = {1,2};
    m.phase = Phase::Result;
    m.winner = 1;
    m.pickupOwner = {0,1,-1,1,0};
    m.control={16,349};m.outcome=Outcome::Beacon;
    for(auto& p:m.players) {
        p.vault=vaultTicks-1;p.vaultFrom={1,2,3};p.vaultTo={4,5,6};
        p.burst=sidestepCycle;p.sideHeld=true;p.reachAge=reachTicks;p.lure=lureTicks;p.spare=Spare::Lure;p.lureOrigin={1,2,3};
    }
    auto bytes = net::encode(m,1,MatchClock::Paused);
    net::Reader reader{{bytes.bytes.data(),bytes.used}};
    Snapshot snap;
    require(net::decode(reader,snap) && snap.clock==MatchClock::Paused && snap.match.score == m.score && snap.match.winner == 1 &&
            snap.match.players[1].ack == 34 && snap.match.players[1].splashing &&
            snap.match.control==m.control && snap.match.outcome==m.outcome &&
            snap.match.players[0].carrying && snap.match.pickupOwner == m.pickupOwner,"snapshot encoding");
    for(const auto& p:snap.match.players)
        require(p.vault==vaultTicks-1 && p.vaultFrom.z==3 && p.vaultTo.y==5 &&
                p.reachAge==reachTicks && p.burst==sidestepCycle && p.sideHeld && p.lure==lureTicks && p.lureOrigin.z==3,"missing movement state");
    auto fitted=m;
    auto& user=fitted.players[0];
    user.lure=0;user.carrying=false;user.spare=Spare::Seals;user.seals=sealTicks-26;
    auto receive=[&](){
        const auto packet=net::encode(fitted,0);
        return net::decode({{packet.bytes.data(),packet.used}},snap);
    };
    require(receive() && snap.match.players[0].seals==sealTicks-26 &&
            snap.match.players[0].spare==Spare::Seals,"lost tide seals");
    user.seals=sealTicks+1;
    require(!receive(),"excess seal charge accepted");
    user.seals=1;user.spare=Spare::Lure;
    require(!receive(),"two items made from one cell");
    user.seals=0;user.spare=Spare::Unspent;
    auto& mantle=fitted.players[1];
    mantle.reachAge=0;mantle.vault=0;
    mantle.swipe=swipeTicks;mantle.strikeHeld=true;
    require(receive() && snap.match.players[1].swipe==swipeTicks && snap.match.players[1].strikeHeld,
            "Free swipe dropped");
    mantle.reachAge=1;
    require(!receive(),"Reach and swipe played together");
    net::CommandBatch commands;
    for(unsigned n=1;n<=4;++n)commands.append({Input{n,0,1,0,0,Strike,n+120}});
    // Simulate an expired or dropped transition. No held bit remains by
    // the time the next batch arrives, only the cumulative press count.
    auto& released=commands.data[3];
    released.input.buttons=0;
    released.guide=true;
    // Use the same key-to-counter mapping as Peer::send. Island actions
    // follow these two in the packet, so neither counter is a tail slot.
    for(std::size_t i=0;i<net::pulse.size();++i)
        if(net::pulse[i]==Strike || net::pulse[i]==Focus)released.presses[i]=1;
    const auto payload=net::encode(commands);
    net::CommandBatch decoded;
    require(net::decode({{payload.bytes.data(),payload.used}},decoded) && decoded.count==4 &&
            decoded.data[0].input.viewTick==121 && decoded.data[3].input.viewTick==124,"view tick lost");
    const auto& last=decoded.data[3];
    require(last.presses==released.presses,"press counters changed in transit");
    require(!decoded.data.front().guide && last.guide && decoded.data.front().input.buttons==Strike && !last.input.buttons &&
            last.missed({},Role::Alien)==(Focus|Strike) &&
            !last.missed(last.presses,Role::Alien) && !last.missed({},Role::Cyborg),
            "lost, repeated or misattributed strike or pulse");
    reader.bytes = reader.bytes.first(bytes.used-1);
    require(!net::decode(reader,snap),"truncated snapshot accepted");
    require(net::newer(1,0xfffffffeu) && !net::newer(65,67),"sequence comparison");
}

// Each process owns exactly one GNS endpoint. A failed assertion also tears
// down the processes launched by this test, including a stalled server.
class Child {
    HANDLE process{};
public:
    Child(const fs::path& exe, const std::wstring& args) {
        auto line = L"\""+exe.wstring()+L"\" "+args;
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION info{};
        require(CreateProcessW(exe.c_str(),line.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,
                               &startup,&info) != FALSE,"Could not start "+exe.string());
        CloseHandle(info.hThread);
        process = info.hProcess;
    }
    Child(const Child&) = delete;
    Child& operator=(const Child&) = delete;
    ~Child() {
        if (WaitForSingleObject(process,0) == WAIT_TIMEOUT) {
            TerminateProcess(process,2);
            WaitForSingleObject(process,2000);
        }
        CloseHandle(process);
    }
    void finish(DWORD ms) {
        require(WaitForSingleObject(process,ms) == WAIT_OBJECT_0,"Child process did not exit");
        DWORD code{};
        require(GetExitCodeProcess(process,&code) != FALSE && code == 0,"Child process failed");
    }
};

Snapshot waitFor(Peer& peer, Phase phase, int seat) {
    auto deadline = Clock::now()+7s;
    while (Clock::now() < deadline) {
        auto next = peer.poll();
        require(!peer.failed(),peer.status());
        if (next && next->match.phase == phase) {
            require(next->seat == seat,"Incorrect seat assignment");
            return *next;
        }
        std::this_thread::sleep_for(2ms);
    }
    throw std::runtime_error("No expected phase, "+peer.status());
}

void readGuide(Peer& peer,std::uint32_t& seq) {
    auto start=waitFor(peer,Phase::Prepare,0);
    require(start.clock==MatchClock::Practice,"practice not advertised");
    const auto deadline=Clock::now()+2s;
    while(Clock::now()<deadline) {
        peer.send(Input{++seq},true);
        if(auto stopped=peer.poll();stopped && stopped->clock==MatchClock::Paused) {
            const auto frozen=stopped->match;
            const auto until=Clock::now()+5400ms;
            while(Clock::now()<until) {
                require(!peer.poll() && !peer.failed(),"pause advanced or timed out");
                std::this_thread::sleep_for(5ms);
            }
            const auto resumeBy=Clock::now()+2s;
            while(Clock::now()<resumeBy) {
                peer.send(Input{++seq});
                if(auto resumed=peer.poll()) {
                    auto ticks=resumed->match.tick-frozen.tick;
                    require(resumed->clock==MatchClock::Practice && ticks>0 && ticks<=12 &&
                            frozen.remaining-resumed->match.remaining==ticks,"practice clock jumped");
                    std::cout<<"Practice resumed after 5.4 s at tick "<<frozen.tick<<" + "<<ticks<<std::endl;
                    return;
                }
                std::this_thread::sleep_for(16ms);
            }
            throw std::runtime_error("Unable to resume practice");
        }
        std::this_thread::sleep_for(16ms);
    }
    throw std::runtime_error("Practice clock did not stop");
}

void exercise(Peer& peer, const World& w, int seat, bool practice, std::uint32_t& seq) {
    auto snap = waitFor(peer,Phase::Prepare,seat);
    const auto start = Clock::now();
    const auto firstTick = snap.match.tick;
    auto bothSince = Clock::time_point{};
    bool collected = false, built = false, jumped = false, airborne = false;
    int received = 0;
    std::uint32_t ack = snap.match.players[seat].ack;
    while (Clock::now()-start < 9s) {
        if (auto next = peer.poll()) {
            require(next->clock==(practice?MatchClock::Practice:MatchClock::Duel),"Unexpected pause");
            require(net::newer(next->match.tick,snap.match.tick),"Stale snapshot");
            snap = *next;
            ++received;
        }
        require(!peer.failed(),peer.status());
        const auto& me = snap.match.players[seat];
        const auto& other = snap.match.players[1-seat];
        require(snap.match.phase == Phase::Prepare && other.active && me.active,"Lost active seat");
        require(!net::newer(ack,me.ack) && !net::newer(me.ack,seq),"Invalid acknowledgement");
        ack = me.ack;
        const auto target = w.pickups[seat];
        const float x = target.x-me.feet.x, z = target.z-me.feet.z;
        // Aim out into the yard. Facing the opposite spawn here can overlap the stair base.
        Input input{++seq,0,0,(seat ? .5f : -.5f)*std::numbers::pi_v<float>,0,0};
        if (!collected && std::hypot(x,z) > 1.15f) {
            input.yaw = std::atan2(x,-z);
            input.forward = 1;
            input.buttons = Sprint;
        } else if (!collected) {
            input.buttons = Interact;
            collected = true;
        } else if (me.carrying && !built) {
            input.buttons = Shelter;
            built = true;
        } else if (me.deployed && !jumped) {
            input.buttons = Jump;
            jumped = true;
        }
        if (jumped && me.feet.y > .2f) airborne = true;
        // Send faster than the simulation. Single-sample E/Q/Jump must survive
        // the next input arriving before a simulation tick consumes them.
        // Even an explicit pause request cannot stop a two-player host.
        peer.send(input,!practice && seat==0);
        if (airborne && me.deployed && other.deployed && me.ack > 0 &&
            snap.match.pickupOwner[seat] == seat && snap.match.pickupOwner[1-seat] == 1-seat) {
            if (bothSince == Clock::time_point{}) bothSince = Clock::now();
            if (Clock::now()-bothSince > (seat ? 800ms : 250ms)) {
                auto ticks = snap.match.tick-firstTick;
                require(received > 10 && received <= static_cast<int>(ticks/2)+1,"Snapshot cadence");
                std::cout << "Seat " << seat << " ticks " << ticks << ", states " << received
                          << ", ack " << ack << ", both shelters, jump OK" << std::endl;
                return;
            }
        }
        std::this_thread::sleep_for(3ms);
    }
    const auto& p = snap.match.players[seat];
    std::cerr << "Seat " << seat << " at " << p.feet.x << ' ' << p.feet.y << ' ' << p.feet.z
              << ", carrying " << p.carrying << ", deployed " << p.deployed << ", ack " << p.ack
              << ", saw jump " << airborne << ", practice " << practice << '\n';
    throw std::runtime_error("Peer exercise timed out");
}

void practiceRematch(Peer& peer, std::uint32_t& seq) {
    auto deadline = Clock::now()+70s;
    bool sawHunt = false, ready = false;
    while (Clock::now() < deadline) {
        Input input{++seq};
        if (auto snap = peer.poll()) {
            const auto& m = snap->match;
            if (m.phase == Phase::Hunt) sawHunt = true;
            if (m.phase == Phase::Result && !ready) {
                require(sawHunt && m.winner == 1 && m.score[1] == 1,"Missing practice tag");
                input.buttons = Ready;
                ready = true;
            }
            if (ready && m.phase == Phase::Prepare && m.round == 2) {
                require(m.players[0].role == Role::Alien && m.players[1].role == Role::Cyborg &&
                        m.score[1] == 1 && !m.players[0].deployed,"Bad practice rematch");
                std::cout << "Live practice tag and Ready role swap OK" << std::endl;
                return;
            }
        }
        require(!peer.failed(),peer.status());
        peer.send(input);
        std::this_thread::sleep_for(10ms);
    }
    throw std::runtime_error("Live practice rematch timed out");
}

void checkRejection(std::uint64_t fingerprint, NetworkOptions options, const char* expected) {
    Peer peer(fingerprint,options);
    const auto deadline = Clock::now()+6s;
    while (!peer.failed() && Clock::now()<deadline) {
        require(!peer.poll(),"Server admitted rejected peer");
        std::this_thread::sleep_for(2ms);
    }
    require(peer.failed() && peer.status().find(expected)!=std::string::npos,
            "Expected rejection, got "+peer.status());
    std::cout << peer.status() << std::endl;
}
} // namespace

int wmain(int argc, wchar_t** argv) try {
    checkWire();
    bool guest = false, mismatch = false, fullRound = false, overflow = false;
    NetworkOptions options;
    options.port = 27681;
    fs::path map;
    for (int i=1; i<argc; ++i) {
        std::wstring_view arg(argv[i]);
        if (arg == L"--map" && i+1<argc) map = argv[++i];
        else if (arg == L"--port" && i+1<argc) {
            auto port = std::stoul(argv[++i]);
            require(port >= 1 && port <= 65535,"Invalid port");
            options.port = static_cast<std::uint16_t>(port);
        } else if (arg == L"--impaired") options.impaired = true;
        else if (arg == L"--practice") options.practice = true;
        else if (arg == L"--round") { options.practice = true; fullRound = true; }
        else if (arg == L"--guest") guest = true;
        else if (arg == L"--mismatch") mismatch = true;
        else if (arg == L"--overflow") overflow = true;
        else if (map.empty()) map = arg;
        else throw std::runtime_error("Unknown argument");
    }
    require(!map.empty(),"Usage: undertow_local_pair --map <path> [--port N] [--impaired] [--practice | --round]");
    map = fs::absolute(map);
    const auto w = readWorld(map);
    std::uint32_t seq = 0;
    if (mismatch) {
        checkRejection(w.fingerprint^1,options,"mismatch");
        return 0;
    }
    if (overflow) {
        checkRejection(w.fingerprint,options,"full");
        return 0;
    }
    if (guest) {
        Peer second(w.fingerprint,options);
        exercise(second,w,1,false,seq);
        return 0;
    }
    const auto self = fs::absolute(argv[0]);
    const auto args = L"--map \""+map.wstring()+L"\" --port "+std::to_wstring(options.port)+
                      (options.impaired ? L" --impaired" : L"");
    Child server(self.parent_path()/L"undertow_server.exe",args+L" --exit-when-empty"+
                 (options.practice ? L" --practice" : L""));
    std::this_thread::sleep_for(220ms);
    {
        Peer first(w.fingerprint,options);
        if (options.practice) {
            readGuide(first,seq);
            exercise(first,w,0,true,seq);
            Child extra(self,args+L" --overflow");
            extra.finish(7000);
            if (fullRound) practiceRematch(first,seq);
        } else {
            waitFor(first,Phase::Waiting,0);
            Child bad(self,args+L" --mismatch");
            bad.finish(7000);
            for (int attempt=0; attempt<2; ++attempt) {
                Child second(self,args+L" --guest");
                exercise(first,w,0,false,seq);
                second.finish(6000);
                waitFor(first,Phase::Waiting,0);
            }
        }
    }
    server.finish(7000);
    std::cout << "Local process check passed, server exited.\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << "Pair check failed: " << e.what() << '\n';
    return 1;
}
