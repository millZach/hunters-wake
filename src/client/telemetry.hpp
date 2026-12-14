#pragma once
#include "undertow/match.hpp"
#include <cstdint>
#include <vector>
#include <span>
#include <string_view>

namespace undertow {
// Collected only for an explicit diagnostic session. This never transmits data.
struct Telemetry {
    int seat{-1};
    bool replay{};
    float water{};
    std::array<std::vector<float>,6> gpu;
    std::array<std::vector<float>,3> triangles;
    std::uint32_t firstTick{},lastTick{},round{},snapshots{},releaseCount{},resultCount{};
    std::uint32_t interpolatedGaps{},worstGap{},recalls{},hardCorrections{},disconnects{};
    std::uint32_t lastDeparture{},highestRound{},worstTick{};
    std::vector<float> correction,liveCorrection,finishCorrection,offset,interval;
    struct Reconciliation {
        std::uint32_t tick{},previousTick{},seq{},ack{},previousAck{},pending{},round{};
        Phase phase{};
        Vec3 old{},authority{},replayed{},velocity{};
        float metres{};
    };
    std::uint32_t boundedSteps{};
    std::vector<float> rivalReturn;
    std::uint32_t largestQueue{},longestAckPause{},ackPause{},maxAdvance{};
    Reconciliation worstLive{},worstFreeze{};
    std::vector<Reconciliation> discontinuities;
    float peakCorrection{};
    void print(bool rendering,int cap) const;
};
void imageReport(std::string_view,std::span<const std::uint8_t>,unsigned width,unsigned height);
void audioReport(std::span<const std::int16_t>,int rate,std::size_t clipped);
} // namespace undertow
