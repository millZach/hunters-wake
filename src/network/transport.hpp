#pragma once
#include "wire.hpp"

#include <steam/steamnetworkingsockets.h>
#include <steam/isteamnetworkingutils.h>
#include <chrono>
#include <stdexcept>

namespace undertow::net {
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

inline SteamNetworkingIPAddr loopback(std::uint16_t port) {
    SteamNetworkingIPAddr addr;
    addr.Clear();
    addr.SetIPv4(0x7f000001u,port);
    return addr;
}

struct Runtime {
    ISteamNetworkingSockets* api{};
    Runtime() {
        SteamNetworkingErrMsg message{};
        if (!GameNetworkingSockets_Init(nullptr,message))
            throw std::runtime_error(std::string("GameNetworkingSockets: ")+message);
        api = SteamNetworkingSockets();
        // Direct IP sockets only. The pinned GNS package is built with ICE off.
        auto* utils = SteamNetworkingUtils();
        utils->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_TimeoutInitial,3500);
        utils->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_TimeoutConnected,4000);
        utils->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_NagleTime,0);
    }
    ~Runtime() { GameNetworkingSockets_Kill(); }
    Runtime(const Runtime&) = delete;
    Runtime& operator=(const Runtime&) = delete;

    bool transmit(HSteamNetConnection conn, const Writer& w, bool reliable = false) const {
        return api->SendMessageToConnection(conn,w.bytes.data(),static_cast<std::uint32_t>(w.used),
            reliable ? k_nSteamNetworkingSend_ReliableNoNagle : k_nSteamNetworkingSend_UnreliableNoNagle,
            nullptr) == k_EResultOK;
    }
};

struct Message {
    SteamNetworkingMessage_t* raw{};
    ~Message() { if (raw) raw->Release(); }
    Reader reader() const {
        return {{static_cast<const std::uint8_t*>(raw->m_pData),static_cast<std::size_t>(raw->m_cbSize)}};
    }
};
} // namespace undertow::net
