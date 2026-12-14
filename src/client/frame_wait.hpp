#pragma once
#include <algorithm>
#include <chrono>
#include <thread>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#endif

namespace undertow {
// Absolute deadlines prevent a late wake from shifting every later frame.
// A per-client timer keeps this independent of the system timer period.
class FrameWait {
    using Clock=std::chrono::steady_clock;
#ifdef _WIN32
    HANDLE timer=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                        TIMER_MODIFY_STATE|SYNCHRONIZE);
#endif
public:
    FrameWait()=default;
    FrameWait(const FrameWait&)=delete;
    FrameWait& operator=(const FrameWait&)=delete;
    ~FrameWait() {
#ifdef _WIN32
        if(timer)CloseHandle(timer);
#endif
    }
    // Keep the absolute cadence through small wake-up errors, but never
    // chase a missed deadline with a burst of very short frames. The match
    // advances by elapsed time independently of this presentation limit.
    static Clock::time_point nextDeadline(Clock::time_point scheduled,Clock::time_point start,int hz) {
        const auto period=std::chrono::duration_cast<Clock::duration>(
            std::chrono::nanoseconds(1'000'000'000ll/hz));
        return std::max(scheduled,start-period/20)+period;
    }
    void until(Clock::time_point target) {
        using namespace std::chrono;
        const auto now=Clock::now();
        if(target<=now)return;
#ifdef _WIN32
        if(timer) {
            // Wake slightly early and pause only for the fraction of a
            // millisecond that the scheduler cannot reliably resolve.
            const auto budget=target-now-microseconds(510);
            if(budget>microseconds(0)) {
                LARGE_INTEGER due{};
                due.QuadPart=-duration_cast<nanoseconds>(budget).count()/100-1;
                if(!SetWaitableTimer(timer,&due,0,nullptr,nullptr,FALSE) ||
                   WaitForSingleObject(timer,INFINITE)!=WAIT_OBJECT_0) {
                    std::this_thread::sleep_until(target);
                    return;
                }
            }
            while(Clock::now()<target)YieldProcessor();
            return;
        }
#endif
        std::this_thread::sleep_until(target);
    }
};
} // namespace undertow
