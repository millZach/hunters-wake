#include "../network/host.hpp"
#include "undertow/island.hpp"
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
    std::filesystem::path map,recording;
    bool island=false,exitWhenEmpty = false;
    std::wstring_view first=L"kestrel",second;
    for (int i=1; i<argc; ++i) {
        std::wstring_view arg(argv[i]);
        if (arg == L"--map" && i+1<argc) map = argv[++i];
        else if (arg == L"--island")island=true;
        else if (arg == L"--record" && i+1<argc) recording=argv[++i];
        else if(arg==L"--role" && i+1<argc)first=argv[++i];
        else if(arg==L"--opponent" && i+1<argc)second=argv[++i];
        else if(arg==L"--difficulty" && i+1<argc) {
            const std::wstring_view mode(argv[++i]);
            if(mode==L"relaxed")options.difficulty=undertow::Difficulty::Relaxed;
            else if(mode==L"veteran")options.difficulty=undertow::Difficulty::Veteran;
            else if(mode!=L"standard")throw std::runtime_error("Expected relaxed, standard or veteran");
        } else if(arg==L"--seed" && i+1<argc) {
            const std::wstring seed(argv[++i]);
            if(seed.empty()||seed.size()>10||seed.find_first_not_of(L"0123456789")!=seed.npos||
               std::stoull(seed)>4294967295ull)throw std::runtime_error("Expected an unsigned 32-bit seed");
            options.seed=std::uint32_t(std::stoull(seed));
        } else if (arg == L"--port" && i+1<argc) {
            std::wstring_view value(argv[++i]);
            if (value.empty() || value.size()>5 || value.find_first_not_of(L"0123456789") != value.npos)
                throw std::runtime_error("Invalid --port");
            auto port = std::stoul(std::wstring(value));
            if (port == 0 || port > 65535) throw std::runtime_error("--port must be 1 to 65535");
            options.port = static_cast<std::uint16_t>(port);
        } else if (arg == L"--practice") options.practice = true;
        else if (arg == L"--impaired") options.impaired = true;
        else if (arg == L"--exit-when-empty") exitWhenEmpty = true;
        else throw std::runtime_error("Expected --map <path> [--port N] [--practice] [--impaired] [--record path.jsonl] [--exit-when-empty]");
    }
    if (map.empty()) throw std::runtime_error("--map <path> is required");
    options.select(first,second);
    auto world = undertow::readWorld(map);
    if(island)undertow::expandIsland(world);
    std::signal(SIGINT,stop);
    std::signal(SIGTERM,stop);
    return undertow::net::runServer(world,options,exitWhenEmpty,stopping,recording);
} catch (const std::exception& e) {
    std::cerr << "Undertow server: " << e.what() << '\n';
    return 1;
}
