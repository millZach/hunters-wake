#pragma once
#include <cstdint>
#include <vector>

namespace undertow {
// Collected only for an explicit diagnostic session. This never transmits data.
struct Telemetry {
    int seat{-1};
    std::uint32_t firstTick{},lastTick{},round{},snapshots{},releaseCount{},resultCount{};
    std::uint32_t interpolatedGaps{},worstGap{},recalls{},hardCorrections{},disconnects{};
    std::uint32_t lastDeparture{},highestRound{},worstTick{};
    std::vector<float> correction,liveCorrection,finishCorrection,offset,interval;
    float peakCorrection{};
    void print(bool rendering,int cap) const;
};
} // namespace undertow
