#pragma once
#include "undertow/network.hpp"

#include <bit>
#include <cmath>
#include <cstring>
#include <span>
#include <type_traits>

namespace undertow::net {
static_assert(std::endian::native == std::endian::little && sizeof(float) == 4);
constexpr std::uint32_t protocol = 0x11575455; // UTW, revision 17
enum class Kind : std::uint8_t { Hello, Command, State };
struct Hello { std::uint64_t fingerprint{}; bool impaired{}; };
constexpr std::array<std::uint16_t,12> pulse{Jump,Interact,Shelter,Ready,Strike,Focus,Mend,Bind,Ward,Decoy,Evolve,Shroud};
using Presses=std::array<std::uint32_t,pulse.size()>;
constexpr std::uint16_t held = Sprint|Crouch|Focus|Strike|Scope;
struct Command {
    Input input;
    // Every newer sample also covers short presses missing from the stream.
    Presses presses{};
    bool guide{};
    // Recover brief strike and pulse taps for Mantle. Never prolong
    // Kestrel's continuous track by reconstructing a released focus.
    std::uint16_t missed(const Presses& processed,Role role) const {
        std::uint16_t result{};
        for(std::size_t i=0;i<pulse.size();++i)
            if(processed[i]!=presses[i] && (role==Role::Alien || !(pulse[i]&(Focus|Strike))))
                result|=pulse[i];
        return result;
    }
};
// Three previous ticks allow a late packet to fill a short gap without
// waiting for round-trip retransmission. Fits under the same message limit.
struct CommandBatch {
    std::array<Command,4> data{};
    std::uint8_t count{};
    void append(const Command& cmd) {
        if(count==data.size()) {
            for(unsigned i=1;i<count;++i)data[i-1]=data[i];
            --count;
        }
        data[count++]=cmd;
    }
};
inline bool newer(std::uint32_t a, std::uint32_t b) {
    return static_cast<std::int32_t>(a-b) > 0;
}

// Fixed fields avoid transmitting compiler padding or C++ bool representations.
struct Writer {
    std::array<std::uint8_t,1100> bytes{};
    std::size_t used{};
    template<class T> void scalar(T value) {
        static_assert(std::is_arithmetic_v<T> || std::is_enum_v<T>);
        if (used+sizeof(T) > bytes.size()) std::terminate();
        std::memcpy(bytes.data()+used,&value,sizeof(T));
        used += sizeof(T);
    }
    void vec(Vec3 v) { scalar(v.x); scalar(v.y); scalar(v.z); }
    explicit Writer(Kind k) { scalar(protocol); scalar(k); }
};
struct Reader {
    std::span<const std::uint8_t> bytes;
    bool ok{true};
    template<class T> T scalar() {
        T value{};
        if (bytes.size() < sizeof(T)) { ok = false; return value; }
        std::memcpy(&value,bytes.data(),sizeof(T));
        bytes = bytes.subspan(sizeof(T));
        if constexpr (std::is_floating_point_v<T>) if (!std::isfinite(value)) ok = false;
        return value;
    }
    Vec3 vec() { return {scalar<float>(),scalar<float>(),scalar<float>()}; }
    bool header(Kind k) { return scalar<std::uint32_t>() == protocol && scalar<Kind>() == k; }
    bool done() const { return ok && bytes.empty(); }
};

inline Writer encode(Hello hello) {
    Writer w(Kind::Hello);
    w.scalar(hello.fingerprint);
    w.scalar<std::uint8_t>(hello.impaired);
    return w;
}
inline bool decode(Reader r, Hello& h) {
    if (!r.header(Kind::Hello)) return false;
    h.fingerprint = r.scalar<std::uint64_t>();
    h.impaired = r.scalar<std::uint8_t>() != 0;
    return r.done();
}
inline Writer encode(const CommandBatch& batch) {
    Writer w(Kind::Command);
    w.scalar(batch.count);
    for(unsigned i=0;i<batch.count;++i) {
        const auto& in=batch.data[i].input;
        w.scalar(in.seq);w.scalar(in.forward);w.scalar(in.strafe);
        w.scalar(in.yaw);w.scalar(in.pitch);w.scalar<std::uint16_t>(in.buttons&held);w.scalar(in.viewTick);
        for(auto n:batch.data[i].presses)w.scalar(n);
        w.scalar<std::uint8_t>(batch.data[i].guide);
    }
    return w;
}
inline bool decode(Reader r,CommandBatch& batch) {
    if(!r.header(Kind::Command))return false;
    batch.count=r.scalar<std::uint8_t>();
    if(!batch.count || batch.count>batch.data.size())return false;
    for(unsigned i=0;i<batch.count;++i) {
        auto& command=batch.data[i];
        auto& in=command.input;
        in.seq=r.scalar<std::uint32_t>();in.forward=r.scalar<float>();in.strafe=r.scalar<float>();
        in.yaw=r.scalar<float>();in.pitch=r.scalar<float>();in.buttons=r.scalar<std::uint16_t>();in.viewTick=r.scalar<std::uint32_t>();
        for(auto& n:command.presses)n=r.scalar<std::uint32_t>();
        const auto guide=r.scalar<std::uint8_t>();
        command.guide=guide!=0;
        if(!r.ok || guide>1 || in.buttons&~held || std::abs(in.yaw)>1e6f || std::abs(in.pitch)>1.6f ||
            std::abs(in.forward)>1.001f || std::abs(in.strafe)>1.001f ||
            (i && !newer(in.seq,batch.data[i-1].input.seq)))return false;
    }
    return r.done();
}
// Use one field list for both directions. No native bool, compiler padding,
// or implicit enum size is put on the wire.
template<class Stream,class M> bool islandState(Stream& s,M& m) {
    auto field=[&](auto& value) {
        using T=std::remove_cvref_t<decltype(value)>;
        if constexpr(std::is_same_v<Stream,Writer>) {
            if constexpr(std::is_same_v<T,Vec3>)s.vec(value);
            else if constexpr(std::is_same_v<T,bool>)s.template scalar<std::uint8_t>(value);
            else s.scalar(value);
        } else {
            if constexpr(std::is_same_v<T,Vec3>)value=s.vec();
            else if constexpr(std::is_same_v<T,bool>){
                const auto n=s.template scalar<std::uint8_t>();
                if(n>1)s.ok=false;
                value=n!=0;
            } else value=s.template scalar<T>();
        }
    };
    for(auto& p:m.players) {
        auto& k=p.pack;
        for(auto& n:k.goods){field(n);if(n>bagLimit)return false;}
        field(k.health);field(k.shade);field(k.cooldown);field(k.wound);field(k.hit);field(k.snared);
        field(k.eventTime);field(k.serial);field(k.harvests);field(k.crafted);field(k.defeated);
        field(k.event);field(k.bond);field(k.scoped);field(k.target);
        if(k.health>100||k.shade>100||k.bond>Bond::Stealth||k.event>FieldEvent::Bound||int(k.target)<-1||
           int(k.target)>int(herdSize)||k.defeated>herdSize)return false;
    }
    for(auto& n:m.field.taken)field(n);
    for(auto* work:{&m.field.walls,&m.field.rings})for(auto& row:*work)for(auto& piece:row) {
        field(piece.active);
        if(piece.active)field(piece.at);
        else if constexpr(std::is_same_v<Stream,Reader>)piece.at={};
    }
    for(auto& b:m.field.bears) {
        field(b.feet);field(b.yaw);field(b.stride);field(b.health);field(b.warn);
        field(b.rest);field(b.bound);field(b.recoil);field(b.target);field(b.claimed);
        if(b.health>100||int(b.target)<-2||int(b.target)>1||(b.warn&&int(b.target)<0))return false;
    }
    return true;
}
inline Writer encode(const Match& m, int seat,MatchClock clock=MatchClock::Duel) {
    Writer w(Kind::State);
    w.scalar<std::uint8_t>(static_cast<std::uint8_t>(seat));
    w.scalar(clock);
    w.scalar(m.tick); w.scalar(m.round); w.scalar(m.remaining); w.scalar(m.huntElapsed);
    w.scalar(m.phase); w.scalar(m.winner); w.scalar(m.water);
    for (auto id : m.pickupOwner) w.scalar(id);
    for (auto score : m.score) w.scalar(score);
    w.scalar(m.outcome);
    w.scalar<std::uint8_t>(int(m.roster.rook)|int(m.roster.sail)<<1|int(m.wild)<<2);
    for(auto ticks:m.control)w.scalar(ticks);
    for (const auto& p : m.players) {
        w.vec(p.feet); w.vec(p.velocity); w.vec(p.shelter);
        w.scalar(p.yaw); w.scalar(p.pitch); w.scalar(p.focus);
        w.scalar(p.pulse); w.scalar(p.grace); w.scalar(p.jumpWindow); w.scalar(p.groundWindow);
        w.scalar(p.reachAge);w.scalar(p.swipe);w.scalar<std::uint8_t>(p.strikeHeld);
        w.scalar(p.vault);w.scalar(p.burst);w.scalar<std::uint8_t>(p.sideHeld);
        if(p.vault){w.vec(p.vaultFrom);w.vec(p.vaultTo);}
        w.scalar(p.lure);w.scalar(p.spare);w.scalar(p.seals);
        if(p.lure)w.vec(p.lureOrigin);
        w.scalar(p.ack); w.scalar(p.role); w.scalar(p.escape); w.scalar<std::uint8_t>(p.aiming);
        w.scalar<std::uint8_t>(int(p.active) | p.grounded<<1 | p.crouched<<2 | p.carrying<<3 |
                               p.deployed<<4 | p.splashing<<5 | p.ready<<6 | p.recalled<<7);
    }
    if(m.wild&&!islandState(w,m))std::terminate();
    return w;
}
inline bool decode(Reader r, Snapshot& out) {
    if (!r.header(Kind::State)) return false;
    out.seat = r.scalar<std::uint8_t>();
    out.clock=r.scalar<MatchClock>();
    if(out.clock>MatchClock::Paused)return false;
    Match& m = out.match;
    m.tick = r.scalar<std::uint32_t>(); m.round = r.scalar<std::uint32_t>();
    m.remaining = r.scalar<std::uint32_t>(); m.huntElapsed = r.scalar<std::uint32_t>();
    m.phase = r.scalar<Phase>();
    m.winner = r.scalar<std::int8_t>(); m.water = r.scalar<float>();
    for (auto& id : m.pickupOwner) {
        id = r.scalar<std::int8_t>();
        if (id < -1 || id > 1) return false;
    }
    for (auto& score : m.score) score = r.scalar<std::uint16_t>();
    m.outcome=r.scalar<Outcome>();
    const auto choice=r.scalar<std::uint8_t>();
    if(m.outcome>Outcome::Wildlife || choice>7)return false;
    m.roster={bool(choice&1),bool(choice&2)};m.wild=bool(choice&4);
    for(auto& ticks:m.control)ticks=r.scalar<std::uint16_t>();
    if(m.control[0]+m.control[1]>beaconTicks || m.control[0]>beaconGoal || m.control[1]>beaconGoal)return false;
    for (auto& p : m.players) {
        p.feet = r.vec(); p.velocity = r.vec(); p.shelter = r.vec();
        p.yaw = r.scalar<float>(); p.pitch = r.scalar<float>(); p.focus = r.scalar<float>();
        p.pulse = r.scalar<std::uint16_t>(); p.grace = r.scalar<std::uint8_t>();
        p.jumpWindow = r.scalar<std::uint8_t>(); p.groundWindow = r.scalar<std::uint8_t>();
        if (p.pulse>veilCycle || p.grace>focusGrace || p.jumpWindow>7 || p.groundWindow>5) return false;
        p.reachAge=r.scalar<std::uint8_t>();
        p.swipe=r.scalar<std::uint8_t>();
        auto strike=r.scalar<std::uint8_t>();
        if(p.reachAge>reachTicks || p.swipe>swipeTicks || strike>1 || (p.swipe&&p.reachAge))return false;
        p.strikeHeld=strike!=0;
        p.vault=r.scalar<std::uint8_t>();p.burst=r.scalar<std::uint16_t>();
        auto heldSide=r.scalar<std::uint8_t>();
        if(p.vault>=vaultTicks || p.burst>sidestepCycle || heldSide>1)return false;
        p.sideHeld=heldSide!=0;
        if(p.vault){p.vaultFrom=r.vec();p.vaultTo=r.vec();}
        else p.vaultFrom=p.vaultTo={};
        p.lure=r.scalar<std::uint16_t>();
        p.spare=r.scalar<Spare>();p.seals=r.scalar<std::uint16_t>();
        if(p.spare>Spare::Seals || p.lure>lureTicks || p.seals>sealTicks ||
           (p.lure && p.spare!=Spare::Lure) || (p.seals && p.spare!=Spare::Seals))return false;
        p.lureOrigin=p.lure?r.vec():Vec3{};
        p.ack = r.scalar<std::uint32_t>(); p.role = r.scalar<Role>();
        p.escape = r.scalar<std::uint8_t>();
        const auto aiming=r.scalar<std::uint8_t>();
        if(p.escape>escapeWindow || aiming>1)return false;
        p.aiming=aiming!=0;
        const auto flags = r.scalar<std::uint8_t>();
        p.active = flags & 1; p.grounded = flags & 2; p.crouched = flags & 4;
        p.carrying = flags & 8; p.deployed = flags & 16;
        p.splashing = flags & 32; p.ready = flags & 64; p.recalled = flags & 128;
        if (p.role > Role::Alien || p.focus < 0 || p.focus > 1) return false;
    }
    if(m.wild) {
        if(!islandState(r,m))return false;
    } else {
        for(auto& p:m.players)p.pack={};
        m.field={};
        if(m.outcome==Outcome::Wildlife)return false;
    }
    return r.done() && out.seat < 2 && m.players[out.seat].active && m.phase <= Phase::Result &&
           m.winner >= -1 && m.winner <= 1 && m.remaining <= (m.wild?islandHunt:huntTicks) && m.huntElapsed <= (m.wild?islandHunt:huntTicks);
}
} // namespace undertow::net
