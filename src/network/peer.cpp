#include "transport.hpp"

namespace undertow {
using namespace net;

struct Peer::Impl {
    std::optional<Runtime> runtime;
    HSteamNetConnection connection{k_HSteamNetConnection_Invalid};
    Hello hello;
    Command cmd{};
    CommandBatch history;
    Clock::time_point lastReceive{Clock::now()};
    std::string state{"Connecting to localhost"};
    std::uint32_t tick{}, ack{};
    int seat{-1};
    bool closed{}, sentHello{}, sampled{}, dirty{}, edge{}, paused{};

    Impl(std::uint64_t fingerprint, NetworkOptions options) : hello{fingerprint,options.impaired} {
        try {
            runtime.emplace();
            connection = runtime->api->ConnectByIPAddress(loopback(options.port),0,nullptr);
            if (!connection) fail("Could not open local connection");
        } catch (const std::exception& ex) {
            fail(ex.what());
        }
    }

    void close() {
        if (connection) runtime->api->CloseConnection(connection,0,"Left match",false);
        connection = k_HSteamNetConnection_Invalid;
    }
    ~Impl() { close(); }
    void fail(std::string reason) {
        close();
        state = std::move(reason);
        closed = true;
    }

    void flush() {
        if (closed || seat < 0 || !dirty) return;
        if (runtime->transmit(connection,encode(history),edge)) {
            dirty = edge = false;
        }
    }
    void send(const Input& input,bool guide) {
        if (closed || (sampled && !newer(input.seq,cmd.input.seq))) return;
        for (std::size_t i = 0; i < pulse.size(); ++i) {
            if ((input.buttons & pulse[i]) && !(cmd.input.buttons & pulse[i])) {
                ++cmd.presses[i];
                edge = true;
            }
        }
        if(cmd.guide!=guide)edge=true;
        cmd.guide=guide;
        cmd.input = input;
        history.append(cmd);
        dirty = sampled = true;
        flush();
    }

    std::optional<Snapshot> poll() {
        if (closed) return {};
        auto* api = runtime->api;
        api->RunCallbacks();
        SteamNetConnectionInfo_t info{};
        if (!api->GetConnectionInfo(connection,&info)) {
            fail("Local connection closed");
            return {};
        }
        if (info.m_eState == k_ESteamNetworkingConnectionState_ClosedByPeer ||
            info.m_eState == k_ESteamNetworkingConnectionState_ProblemDetectedLocally) {
            fail(info.m_szEndDebug[0] ? info.m_szEndDebug : "Disconnected from localhost");
            return {};
        }
        if (info.m_eState != k_ESteamNetworkingConnectionState_Connected) {
            if (Clock::now()-lastReceive > 5s) fail("Local connection timed out");
            return {};
        }
        if (!sentHello) {
            if (!runtime->transmit(connection,encode(hello),true)) {
                fail("Could not send map fingerprint");
                return {};
            }
            sentHello = true;
            state = "Checking local map";
        }
        std::optional<Snapshot> result;
        for (int i=0; i<256; ++i) {
            Message message;
            if (api->ReceiveMessagesOnConnection(connection,&message.raw,1) <= 0) break;
            Snapshot snap;
            if (!decode(message.reader(),snap)) {
                fail("Incompatible match snapshot");
                return {};
            }
            const auto processed = snap.match.players[snap.seat].ack;
            if (seat >= 0 && (snap.seat != seat || newer(ack,processed)))continue;
            const bool stopped=snap.clock==MatchClock::Paused;
            if(seat>=0 && !newer(snap.match.tick,tick)) {
                // A pause may begin on a tick already displayed. Accept
                // that transition once. Later copies only prove liveness.
                if(!stopped || tick!=snap.match.tick || ack!=processed)continue;
                lastReceive=Clock::now();
                if(paused)continue;
            }
            paused=stopped;
            ack = processed;
            tick = snap.match.tick;
            seat = snap.seat;
            result = snap;
            lastReceive = Clock::now();
            state = snap.match.phase == Phase::Waiting ? "Waiting for second player" : "Connected";
        }
        // A paused window may already have fresh snapshots queued.
        if (Clock::now()-lastReceive > 5s) fail("Local server timed out");
        flush();
        return result;
    }
};

Peer::Peer(std::uint64_t mapFingerprint, NetworkOptions options)
    : impl(std::make_unique<Impl>(mapFingerprint,options)) {}
Peer::~Peer() = default;
void Peer::send(const Input& input,bool guide) { impl->send(input,guide); }
std::optional<Snapshot> Peer::poll() { return impl->poll(); }
const std::string& Peer::status() const { return impl->state; }
bool Peer::failed() const { return impl->closed; }
} // namespace undertow
