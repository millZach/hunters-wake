#pragma once
#include "undertow/match.hpp"
#include <cstdint>
#include <chrono>
#include <vector>
#include <span>
#include <string_view>

namespace undertow {
// Collected only for an explicit diagnostic session. This never transmits data.
struct Telemetry {
    int seat{-1};
    bool replay{};
    std::string_view presentMode{"offscreen"};
    float water{};
    std::array<std::vector<float>,6> gpu;
    std::array<std::vector<float>,3> opaque;
    std::array<std::vector<float>,3> triangles;
    using Clock=std::chrono::steady_clock;
    // Timings for one completed start-to-start interval. The CPU and
    // Vulkan timestamps run concurrently and must not be added together.
    struct Frame {
        std::uint32_t tick{};
        float duration{},work{},acquire{},record{},submit{},present{},idle{},late{};
    };
    std::vector<Frame> frames;
    Clock::time_point start{},finished{};
    Frame pending{};
    // Precondition: sorted, nonempty. Keep the human and JSON readings
    // identical even for an even number of measured intervals.
    static float median(std::span<const float> sorted) {
        return .5f*(sorted[(sorted.size()-1)/2]+sorted[sorted.size()/2]);
    }
    void startFrame(Clock::time_point now,Clock::time_point deadline,bool measure);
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
    std::vector<float> rivalReturn,finishFirst,finishStep;
    std::uint32_t largestQueue{},longestAckPause{},ackPause{},maxAdvance{};
    Reconciliation worstLive{},worstFreeze{};
    std::vector<Reconciliation> discontinuities;
    float peakCorrection{};
    void print(bool rendering,int cap,std::string_view study={}) const;
};
void imageReport(std::string_view,std::span<const std::uint8_t>,unsigned width,unsigned height);
void audioReport(std::span<const std::int16_t>,int rate,std::size_t clipped);
} // namespace undertow
