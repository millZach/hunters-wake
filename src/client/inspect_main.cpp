#include "inspection.hpp"
#include "undertow/island.hpp"
#include <iostream>

int main(int argc,char** argv) try {
    namespace fs=std::filesystem;
    const auto bin=fs::canonical("/proc/self/exe").parent_path();
    const undertow::Options opt(argc,argv,bin);
    if(opt.help) {
        std::cout<<"Hunters Wake / windowless inspection\n"
            "  [--island] --view NAME --capture file.png [--at-ms N] [--width W --height H]\n"
            "  --island --view waterfall --view creek --listen file.wav\n"
            "  --gallery folder (--view NAME ... | --replay FILE --tick N ...)\n"
            "  --replay FILE [--seat 0|1] [--camera first|rear|front|left|right] --capture file.png\n"
            "  --replay FILE --motion --from-tick N --frames N [--fps N --metrics]\n"
            "  --replay FILE --listen file.wav [--seat 0|1 --from-tick N --speakers]\n";
        return 0;
    }
    auto world=undertow::readWorld(opt.map);
    if(opt.island)undertow::expandIsland(world);
    return undertow::inspectOffscreen(opt,world);
} catch(const std::exception& error) {
    std::cerr<<"Hunters Wake: "<<error.what()<<std::endl;
    return 1;
}
