#include "../network/host.hpp"
#include <csignal>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
volatile std::sig_atomic_t stopRequested{};
void stop(int) { stopRequested = 1; }
bool stopping() { return stopRequested != 0; }
}

int wmain(int argc, wchar_t** argv) try {
    undertow::NetworkOptions options;
    std::filesystem::path map;
    bool exitWhenEmpty = false;
    for (int i=1; i<argc; ++i) {
        std::wstring_view arg(argv[i]);
        if (arg == L"--map" && i+1<argc) map = argv[++i];
        else if (arg == L"--port" && i+1<argc) {
            std::wstring_view value(argv[++i]);
            if (value.empty() || value.size()>5 || value.find_first_not_of(L"0123456789") != value.npos)
                throw std::runtime_error("Invalid --port");
            auto port = std::stoul(std::wstring(value));
            if (port == 0 || port > 65535) throw std::runtime_error("--port must be 1 to 65535");
            options.port = static_cast<std::uint16_t>(port);
        } else if (arg == L"--practice") options.practice = true;
        else if (arg == L"--impaired") options.impaired = true;
        else if (arg == L"--exit-when-empty") exitWhenEmpty = true;
        else throw std::runtime_error("Expected --map <path> [--port N] [--practice] [--impaired] [--exit-when-empty]");
    }
    if (map.empty()) throw std::runtime_error("--map <path> is required");
    const auto world = undertow::readWorld(map);
    std::signal(SIGINT,stop);
    std::signal(SIGTERM,stop);
    return undertow::net::runServer(world,options,exitWhenEmpty,stopping);
} catch (const std::exception& e) {
    std::cerr << "Undertow server: " << e.what() << '\n';
    return 1;
}
