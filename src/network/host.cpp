#include "host.hpp"
#include "undertow/island.hpp"
#include "undertow/session.hpp"
#include <fstream>
#include <share.h>
#include "transport.hpp"

#include <algorithm>
#include <deque>
#include <iostream>
#include <random>
#include <thread>
#include <vector>

namespace undertow::net {
namespace {
using Time = Clock::time_point;

template<class T> struct Delayed {
    Time due;
    T data;
};

struct Client {
    HSteamNetConnection conn{};
    int seat{-1};
    bool impaired{}, sampled{};
    Time started{Clock::now()}, received{};
    Command latest{};
    std::deque<Command> queued;
    Time firstQueued{};
    Presses processed{};
    std::deque<Delayed<CommandBatch>> incoming;
    std::deque<Delayed<Writer>> outgoing;

    void receive(const CommandBatch& batch,Time now) {
        for(unsigned i=0;i<batch.count;++i) {
            const auto& cmd=batch.data[i];
            if(sampled && !newer(cmd.input.seq,latest.input.seq))continue;
            auto it=std::find_if(queued.begin(),queued.end(),[&](const Command& pending){
                return !newer(cmd.input.seq,pending.input.seq);
            });
            if(it!=queued.end() && it->input.seq==cmd.input.seq)continue;
            if(queued.empty())firstQueued=now;
            queued.insert(it,cmd);
            received=now;
        }
        // Bound delay after a stall or an oversampling sender. Every retained
        // command includes cumulative press counters so one-shots survive.
        if(queued.size()>8)while(queued.size()>3)queued.pop_front();
    }
    Input consume(const Hunter& p, Time now) {
        if(!sampled) {
            const unsigned warmup=impaired?3:2;
            if(queued.empty() || (queued.size()<warmup && now-firstQueued<40ms))
                return {p.ack,0,0,p.yaw,p.pitch,0};
        }
        if(!queued.empty()) {
            latest=queued.front();
            queued.pop_front();
            sampled=true;
        }
        Input in=latest.input;
        if (now-received > 300ms) {
            in.forward = in.strafe = 0;
            in.buttons = 0;
        }
        in.buttons|=latest.missed(processed,p.role);
        processed = latest.presses;
        return in;
    }
};

class Server {
    Runtime runtime;
    const World& world;
    NetworkOptions options;
    Match match;
    PracticePilot pilot;
    std::ofstream recording;
    std::vector<FrameInputs> frames;
    bool firstBlock=true;
    void resetPilot() {
        pilot.reset(options.seed,{.difficulty=options.difficulty,.readiness=Readiness::FollowPlayer});
    }
    void flushFrames() {
        if(frames.empty())return;
        recording << encodeRecording(world,match,frames,firstBlock) << std::flush;
        if(!recording)throw std::runtime_error("Unable to save the match recording");
        frames.clear();
        firstBlock=false;
    }
    HSteamListenSocket listener{};
    std::vector<Client> clients;
    std::minstd_rand rng{0x2411};
    bool hadConnection{};
    Time emptySince{Clock::now()},nextHeartbeat{};
    // GNS invokes the listen socket's callback synchronously from RunCallbacks.
    static inline Server* instance{};

    static void changed(SteamNetConnectionStatusChangedCallback_t* event) {
        auto* self = instance;
        if (!self || event->m_info.m_hListenSocket != self->listener) return;
        const auto conn = event->m_hConn;
        if (event->m_info.m_eState == k_ESteamNetworkingConnectionState_Connecting) {
            if (event->m_info.m_addrRemote.GetIPv4() != 0x7f000001u || self->clients.size() >= 8 ||
                self->runtime.api->AcceptConnection(conn) != k_EResultOK) {
                self->runtime.api->CloseConnection(conn,1001,"Local server unavailable",false);
                return;
            }
            self->clients.emplace_back().conn = conn;
        } else if (event->m_info.m_eState == k_ESteamNetworkingConnectionState_ClosedByPeer ||
                   event->m_info.m_eState == k_ESteamNetworkingConnectionState_ProblemDetectedLocally) {
            for (auto& client : self->clients)
                if (client.conn == conn) self->disconnect(client,"Peer disconnected");
        }
    }

    Match initialMatch() const {
        auto initial=newMatch(world);
        initial.roster=options.roster;
        if(options.startAlien)std::swap(initial.players[0].role,initial.players[1].role);
        return initial;
    }

    void disconnect(Client& client, const char* reason) {
        runtime.api->CloseConnection(client.conn,1002,reason,false);
        client.conn = k_HSteamNetConnection_Invalid;
        hadConnection = true;
        emptySince = Clock::now();
        if (client.seat < 0) return;
        std::cout << "Seat " << client.seat << " left: " << reason << std::endl;
        const int other = 1-client.seat;
        const auto previous = match.players[other];
        flushFrames();firstBlock=true;
        auto fresh = initialMatch();
        fresh.tick = match.tick;
        if (!options.practice && previous.active) {
            fresh.players[other].active = true;
            fresh.players[other].ack = previous.ack;
        }
        match = fresh;
        resetPilot();
        client.seat = -1;
    }

    void admit(Client& client, Reader reader) {
        Hello hello;
        if (!decode(reader,hello)) return disconnect(client,"Incompatible local protocol");
        if (hello.fingerprint != networkId(world)) return disconnect(client,"Map fingerprint mismatch");
        if (match.players[0].active && match.players[1].active) return disconnect(client,"Match is full");
        client.seat = match.players[0].active ? 1 : 0;
        client.impaired = options.impaired || hello.impaired;
        match.players[client.seat].active = true;
        if(options.practice)match.players[1].active=true;
        std::cout << "Seat " << client.seat << " joined" << (client.impaired ? " (impaired)" : "")
                  << std::endl;
    }

    // Emulate each direction here so --impaired on both ends never doubles RTT.
    Time delivery(Time now) { return now+std::chrono::milliseconds(32+rng()%17); }
    bool loss() { return rng()%100 == 0; }

    void pump(Client& client, Time now) {
        if (!client.conn) return;
        if (client.seat < 0 && now-client.started > 4s)
            return disconnect(client,"Map handshake timed out");
        for (int count=0; count<256; ++count) {
            Message msg;
            if (runtime.api->ReceiveMessagesOnConnection(client.conn,&msg.raw,1) <= 0) break;
            if (client.seat < 0) {
                admit(client,msg.reader());
                if (!client.conn) return;
                continue;
            }
            CommandBatch cmd;
            if (!decode(msg.reader(),cmd)) return disconnect(client,"Invalid input");
            if (!client.impaired) client.receive(cmd,now);
            else if (!loss() || (msg.raw->m_nFlags & k_nSteamNetworkingSend_Reliable)) {
                if (client.incoming.size() >= 256) return disconnect(client,"Input queue full");
                client.incoming.push_back({delivery(now),cmd});
            }
        }
        if (!client.impaired) return;
        std::erase_if(client.incoming,[&](const Delayed<CommandBatch>& item) {
            if (item.due > now) return false;
            client.receive(item.data,now);
            return true;
        });
        while (!client.outgoing.empty() && client.outgoing.front().due <= now) {
            runtime.transmit(client.conn,client.outgoing.front().data);
            client.outgoing.pop_front();
        }
    }

    void publish(Time now,MatchClock clock) {
        for (auto& c : clients) if (c.seat >= 0) {
            auto packet = encode(match,c.seat,clock);
            if (!c.impaired) runtime.transmit(c.conn,packet);
            else if (!loss()) c.outgoing.push_back({delivery(now),packet});
        }
    }
    void advance(Time now) {
        std::array<Input,2> in{};
        for (auto& c : clients) {
            if (c.seat < 0) continue;
            auto& input=in[c.seat];
            input=c.consume(match.players[c.seat],now);
            // Only the lone human on a practice host can stop the clock.
            // Consume guide commands normally so held inputs cannot leak
            // into play and a resume is ordered after its pause.
            if(options.practice && c.latest.guide) {
                if(now>=nextHeartbeat) {
                    publish(now,MatchClock::Paused);
                    nextHeartbeat=now+100ms;
                }
                return;
            }
            const auto age=match.tick+1-input.viewTick;
            if(!needsView(match,match.players[c.seat],input) ||
               !age || age>(c.impaired?maxViewAge:9u))input.viewTick=0;
        }
        if (options.practice && match.players[1].active) in[1] = pilot.sample(world,match,1);
        // Capture only accepted gameplay commands, after network delivery,
        // counter deduplication and practice policy. No raw devices or identity.
        if(recording.is_open() && match.players[0].active && match.players[1].active)
            frames.push_back(in);
        step(world,match,in);
        if(frames.size()>=tickRate)flushFrames();
        nextHeartbeat={};
        if (match.tick % (tickRate/snapshotRate)) return;
        publish(now,options.practice?MatchClock::Practice:MatchClock::Duel);
    }

public:
    Server(const World& w, NetworkOptions opts,const std::filesystem::path& path)
        : world(w),options(opts),match(initialMatch()) {
        resetPilot();
        if(!path.empty()) {
            if(path.extension()!=L".jsonl" || std::filesystem::exists(path))
                throw std::runtime_error("Choose a new .jsonl recording file");
            if(!path.parent_path().empty())std::filesystem::create_directories(path.parent_path());
            recording.open(path.c_str(),std::ios::binary|std::ios::app,_SH_DENYWR);
            if(!recording || recording.tellp()>0)throw std::runtime_error("Could not create the match recording");
            frames.reserve(tickRate);
        }
        SteamNetworkingConfigValue_t callback;
        callback.SetPtr(k_ESteamNetworkingConfig_Callback_ConnectionStatusChanged,
                        reinterpret_cast<void*>(&changed));
        listener = runtime.api->CreateListenSocketIP(loopback(options.port),1,&callback);
        if (!listener) throw std::runtime_error("Cannot listen on 127.0.0.1:"+std::to_string(options.port));
        instance = this;
        std::cout << "Listening on 127.0.0.1:" << options.port
                  << (options.practice ? " (practice)" : "") << std::endl;
    }
    ~Server() {
        instance = nullptr;
        for (auto& c : clients) if (c.conn)
            runtime.api->CloseConnection(c.conn,0,"Local server stopped",false);
        runtime.api->CloseListenSocket(listener);
    }
    void run(bool exitWhenEmpty, bool (*stopping)()) {
        constexpr auto period = std::chrono::nanoseconds(1'000'000'000/tickRate);
        auto next = Clock::now();
        while (!stopping()) {
            runtime.api->RunCallbacks();
            const auto now = Clock::now();
            for (auto& c : clients) pump(c,now);
            std::erase_if(clients,[](const Client& c){ return !c.conn; });
            if (exitWhenEmpty && clients.empty() && now-emptySince > (hadConnection ? 350ms : 30s)) return;
            // Bound catch-up after sleep/debugger pauses. Never integrate a long timestep.
            if (now-next > 4*period) next = now;
            while (next <= now) {
                advance(now);
                next += period;
            }
            std::this_thread::sleep_until(std::min(next,now+2ms));
        }
        flushFrames();
    }
};
} // namespace

int runServer(const World& world, NetworkOptions options, bool exitWhenEmpty, bool (*stopping)(),
              const std::filesystem::path& path) {
    Server server(world,options,path);
    server.run(exitWhenEmpty,stopping);
    return 0;
}
} // namespace undertow::net
