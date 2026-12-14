#include "telemetry.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <numeric>
#include <nlohmann/json.hpp>

namespace undertow {
namespace {
using Json=nlohmann::json;
Json distribution(std::vector<float> samples) {
    if(samples.empty())return nullptr;
    std::sort(samples.begin(),samples.end());
    const auto at=[&](double f){return samples[std::size_t(std::ceil(f*samples.size()))-1];};
    return {{"n",samples.size()},{"median",at(.5)},{"p95",at(.95)},{"p99",at(.99)},
            {"p999",at(.999)},{"max",samples.back()}};
}
}
void Telemetry::print(bool rendering,int cap) const {
    Json out={{"mode",rendering?"hidden_vulkan":"network_only"},{"cap_hz",cap},{"seat",seat},
        {"first_tick",firstTick},{"last_tick",lastTick},{"round",round},{"hunts_observed",releaseCount},
        {"results_observed",resultCount},{"snapshots",snapshots},{"gaps",interpolatedGaps},{"max_gap_ticks",worstGap},
        {"disconnects",disconnects},{"recalls",recalls},{"hard_corrections",hardCorrections},
        {"last_departure_tick",lastDeparture},{"highest_round",highestRound},
        {"reconciliation_m",distribution(correction)},{"peak_correction_tick",worstTick},
        {"playing_correction_m",distribution(liveCorrection)},{"final_freeze_m",distribution(finishCorrection)},
        {"visual_offset_m",distribution(offset)},
        {"interval_ms",distribution(interval)}};
    if(rendering && !interval.empty()) {
        auto tail=interval;
        const auto count=std::size_t(std::ceil(.01*tail.size()));
        std::partial_sort(tail.begin(),tail.begin()+count,tail.end(),std::greater<>());
        out["slowest_one_percent_fps"]=1000.*count/std::accumulate(tail.begin(),tail.begin()+count,0.);
    }
    std::cout<<"UW_METRICS "<<out.dump()<<std::endl;
}
} // namespace undertow
