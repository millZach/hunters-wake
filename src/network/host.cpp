#include "host.hpp"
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
    std::array<std::uint32_t,4> processed{};
    std::deque<Delayed<Command>> incoming;
    std::deque<Delayed<Writer>> outgoing;

    void receive(const Command& cmd, Time now) {
        if (sampled && !newer(cmd.input.seq,latest.input.seq)) return;
        latest = cmd;
        sampled = true;
        received = now;
    }
    Input consume(const Hunter& p, Time now) {
        if (!sampled) return {p.ack,0,0,p.yaw,p.pitch,0};
        Input in = latest.input;
        if (now-received > 300ms) {
            in.forward = in.strafe = 0;
            in.buttons = 0;
        }
        for (std::size_t i=0; i<pulse.size(); ++i) {
            if (processed[i] != latest.presses[i]) in.buttons |= pulse[i];
        }
        processed = latest.presses;
        return in;
    }
};

class Server {
    Runtime runtime;
    const World& world;
    NetworkOptions options;
    Match match;
    HSteamListenSocket listener{};
    std::vector<Client> clients;
    std::minstd_rand rng{0x2411};
    bool hadConnection{};
    Time emptySince{Clock::now()};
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

    void disconnect(Client& client, const char* reason) {
        runtime.api->CloseConnection(client.conn,1002,reason,false);
        client.conn = k_HSteamNetConnection_Invalid;
        hadConnection = true;
        emptySince = Clock::now();
        if (client.seat < 0) return;
        std::cout << "Seat " << client.seat << " left: " << reason << std::endl;
        const int other = 1-client.seat;
        const auto previous = match.players[other];
        auto fresh = newMatch(world);
        fresh.tick = match.tick;
        if (!options.practice && previous.active) {
            fresh.players[other].active = true;
            fresh.players[other].ack = previous.ack;
        }
        match = fresh;
        client.seat = -1;
    }

    void admit(Client& client, Reader reader) {
        Hello hello;
        if (!decode(reader,hello)) return disconnect(client,"Incompatible local protocol");
        if (hello.fingerprint != world.fingerprint) return disconnect(client,"Map fingerprint mismatch");
        if (match.players[0].active && match.players[1].active) return disconnect(client,"Match is full");
        client.seat = match.players[0].active ? 1 : 0;
        client.impaired = options.impaired || hello.impaired;
        match.players[client.seat].active = true;
        if (options.practice) match.players[1].active = true;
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
            Command cmd;
            if (!decode(msg.reader(),cmd)) return disconnect(client,"Invalid input");
            if (!client.impaired) client.receive(cmd,now);
            else if (!loss() || (msg.raw->m_nFlags & k_nSteamNetworkingSend_Reliable)) {
                if (client.incoming.size() >= 256) return disconnect(client,"Input queue full");
                client.incoming.push_back({delivery(now),cmd});
            }
        }
        if (!client.impaired) return;
        std::erase_if(client.incoming,[&](const Delayed<Command>& item) {
            if (item.due > now) return false;
            client.receive(item.data,now);
            return true;
        });
        while (!client.outgoing.empty() && client.outgoing.front().due <= now) {
            runtime.transmit(client.conn,client.outgoing.front().data);
            client.outgoing.pop_front();
        }
    }

    void advance(Time now) {
        std::array<Input,2> in{};
        for (auto& c : clients) {
            if (c.seat >= 0) in[c.seat] = c.consume(match.players[c.seat],now);
        }
        if (options.practice && match.players[1].active) in[1] = practiceInput(world,match,1);
        step(world,match,in);
        if (match.tick % (tickRate/snapshotRate)) return;
        for (auto& c : clients) if (c.seat >= 0) {
            auto packet = encode(match,c.seat);
            if (!c.impaired) runtime.transmit(c.conn,packet);
            else if (!loss()) c.outgoing.push_back({delivery(now),packet});
        }
    }

public:
    Server(const World& w, NetworkOptions opts) : world(w), options(opts), match(newMatch(w)) {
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
    }
};
} // namespace

int runServer(const World& world, NetworkOptions options, bool exitWhenEmpty, bool (*stopping)()) {
    Server server(world,options);
    server.run(exitWhenEmpty,stopping);
    return 0;
}
} // namespace undertow::net
