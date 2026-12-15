#include "telemetry.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <numeric>
#include <nlohmann/json.hpp>

namespace undertow {
namespace {
using Json=nlohmann::json;
Json explain(const Telemetry::Reconciliation& s) {
    if(!s.tick)return nullptr;
    const auto v=[](Vec3 p){return Json::array({p.x,p.y,p.z});};
    const char* phase=s.phase==Phase::Prepare?"prepare":s.phase==Phase::Hunt?"hunt":
                      s.phase==Phase::Result?"result":"waiting";
    return {{"tick",s.tick},{"previous_tick",s.previousTick},{"phase",phase},{"round",s.round},
            {"seq",s.seq},{"ack",s.ack},{"previous_ack",s.previousAck},{"unacked",s.pending},
            {"metres",s.metres},{"old",v(s.old)},{"authority",v(s.authority)},
            {"velocity",v(s.velocity)},{"replayed",v(s.replayed)}};
}
Json distribution(std::vector<float> samples) {
    if(samples.empty())return nullptr;
    std::sort(samples.begin(),samples.end());
    const auto at=[&](double f){return samples[std::size_t(std::ceil(f*samples.size()))-1];};
    return {{"n",samples.size()},{"median",Telemetry::median(samples)},{"p95",at(.95)},{"p99",at(.99)},
            {"p999",at(.999)},{"max",samples.back()}};
}
}
void Telemetry::startFrame(Clock::time_point now,Clock::time_point deadline,bool measure) {
    if(measure && finished>start && frames.size()<100000) {
        using Millis=std::chrono::duration<float,std::milli>;
        pending.duration=Millis(now-start).count();
        pending.work=Millis(finished-start).count();
        pending.idle=Millis(now-finished).count();
        // Only count actual wakeup overshoot, excluding work past the deadline.
        pending.late=finished<deadline?std::max(0.f,Millis(now-deadline).count()):0.f;
        frames.push_back(pending);
    }
    start=now;pending={};
}
void Telemetry::print(bool rendering,int cap,std::string_view study) const {
    Json out={{"mode",rendering?"hidden_vulkan":"network_only"},{"cap_hz",cap},{"seat",seat},
        {"first_tick",firstTick},{"last_tick",lastTick},{"round",round},{"hunts_observed",releaseCount},
        {"results_observed",resultCount},{"snapshots",snapshots},{"gaps",interpolatedGaps},{"max_gap_ticks",worstGap},
        {"disconnects",disconnects},{"recalls",recalls},{"hard_corrections",hardCorrections},
        {"last_departure_tick",lastDeparture},{"highest_round",highestRound},
        {"reconciliation_m",distribution(correction)},{"peak_correction_tick",worstTick},
        {"playing_correction_m",distribution(liveCorrection)},{"final_freeze_m",distribution(finishCorrection)},
        {"visual_offset_m",distribution(offset)},
        {"result_first_eye_step_m",distribution(finishFirst)},{"result_eye_step_m",distribution(finishStep)},
        {"interval_ms",distribution(interval)}};
    if(replay)out={{"mode","replay_vulkan"},{"first_tick",firstTick},{"last_tick",lastTick},
                   {"cap_hz",cap},{"end_water_m",water},{"seat",seat},{"interval_ms",distribution(interval)}};
    if(!replay)out["input_queue"]={{"max_pending",largestQueue},{"longest_ack_pause_ticks",longestAckPause},
                        {"max_ack_advance",maxAdvance},{"bounded_forecast_steps",boundedSteps}};
    if(!replay)out["rival_recall_correction_m"]=distribution(rivalReturn);
    if(!replay)out["worst_playing"]=explain(worstLive);
    if(!replay)out["worst_freeze"]=explain(worstFreeze);
    if(!replay)out["discontinuities"]=Json::array();
    for(const auto& s:discontinuities)out["discontinuities"].push_back(explain(s));
    if(!study.empty())out={{"mode","view_vulkan"},{"view",study},{"cap_hz",cap},{"interval_ms",distribution(interval)}};
    if(rendering) {
        out["present_mode"]=presentMode;
        constexpr const char* names[]={"total","shadow","reflection","opaque","water_rain","resolve_overlay"};
        for(std::size_t i=0;i<gpu.size();++i)out["gpu_ms"][names[i]]=distribution(gpu[i]);
        constexpr const char* parts[]={"hunters","station_props","foliage_sky"};
        for(std::size_t i=0;i<opaque.size();++i)out["opaque_ms"][parts[i]]=distribution(opaque[i]);
        for(std::size_t i=0;i<triangles.size();++i)out["triangles"][names[i+1]]=distribution(triangles[i]);
    }
    if(rendering && !interval.empty()) {
        if(!frames.empty()) {
            const auto report=[&](const char* name,float Frame::* member){
                std::vector<float> samples;
                samples.reserve(frames.size());
                for(const auto& f:frames)samples.push_back(f.*member);
                out["cpu_ms"][name]=distribution(std::move(samples));
            };
            report("work",&Frame::work);report("acquire",&Frame::acquire);
            report("record",&Frame::record);report("submit",&Frame::submit);
            report("present",&Frame::present);
            report("idle",&Frame::idle);report("wake_late",&Frame::late);
            const auto& worst=*std::max_element(frames.begin(),frames.end(),
                [](const Frame& a,const Frame& b){return a.duration<b.duration;});
            out["longest_interval_ms"]={{"tick",worst.tick},{"total",worst.duration},
                {"work",worst.work},{"acquire",worst.acquire},{"record",worst.record},
                {"submit",worst.submit},{"present",worst.present},{"idle",worst.idle},{"wake_late",worst.late}};
            out["over_budget_one_ms"]=std::count_if(frames.begin(),frames.end(),
                [cap](const Frame& f){return f.duration>1000.f/cap+1.f;});
        }
        auto tail=interval;
        const auto count=std::size_t(std::ceil(.01*tail.size()));
        std::partial_sort(tail.begin(),tail.begin()+count,tail.end(),std::greater<>());
        out["slowest_one_percent_fps"]=1000.*count/std::accumulate(tail.begin(),tail.begin()+count,0.);
    }
    std::cout<<"UW_METRICS "<<out.dump()<<std::endl;
}

// Derived from the bytes handed to the PNG writer. These are encoded
// Rec.709 luma values on a 0..255 scale, not physical light readings.
void imageReport(std::string_view file,std::span<const std::uint8_t> bytes,unsigned w,unsigned h) {
    const std::size_t n=std::size_t(w)*h;
    if(!n||bytes.size()<n*4)return;
    std::array<std::size_t,256> bins{};
    std::array<std::uint64_t,40> tiles{};
    std::array<unsigned,40> counts{};
    std::vector<int> previous(w);
    std::uint64_t total=0,edges=0,low=0,high=0;
    for(unsigned y=0;y<h;++y) {
        int left=0;
        for(unsigned x=0;x<w;++x) {
            const auto* p=bytes.data()+4*(std::size_t(y)*w+x);
            const int l=(54*p[0]+183*p[1]+19*p[2]+128)>>8;
            const auto tile=8*(5*y/h)+8*x/w;
            ++counts[tile];tiles[tile]+=l;
            total+=l;++bins[l];
            if(l<=3)++low;
            if(l>=252)++high;
            if(x)edges+=std::abs(l-left);
            if(y)edges+=std::abs(l-previous[x]);
            previous[x]=left=l;
        }
    }
    for(std::size_t i=0;i<tiles.size();++i)
        if(counts[i])tiles[i]=(tiles[i]+counts[i]/2)/counts[i];
    const auto percentile=[&](int p) {
        std::size_t k=0;
        for(int i=0;i<256;++i)if(100*(k+=bins[i])>=n*p)return i;
        return 255;
    };
    const Json metrics={{"mean_luma",double(total)/n},{"p01",percentile(1)},{"p50",percentile(50)},
        {"p99",percentile(99)},{"near_black",double(low)/n},{"near_white",double(high)/n},
        {"mean_neighbor_delta",double(edges)/std::max<std::size_t>(1,2*n-w-h)},{"luma_8x5",tiles}};
    const Json result={{"file",file},{"metrics",metrics}};
    std::cout<<("UW_IMAGE "+result.dump()+"\n");
}

// Measure the exact interleaved samples in the exported stereo WAV. Silence
// uses a finite -120 dBFS floor. A sample peak is distinct from a true peak.
void audioReport(std::span<const std::int16_t> samples,int rate,std::size_t clipped) {
    if(samples.empty()||samples.size()%2||rate<1)return;
    std::array<double,2> energy{},peak{},sum{};
    double lr=0;
    std::size_t silent=0,pause=0;
    const auto frames=samples.size()/2;
    for(std::size_t i=0;i<frames;++i) {
        const auto l=samples[i*2]/32768.,r=samples[i*2+1]/32768.;
        lr+=l*r;
        sum[0]+=l;sum[1]+=r;
        energy[0]+=l*l;energy[1]+=r*r;
        peak[0]=std::max(peak[0],std::abs(l));peak[1]=std::max(peak[1],std::abs(r));
        silent=l==0&&r==0?silent+1:0;
        pause=std::max(pause,silent);
    }
    const auto db=[](double x){return 20*std::log10(std::max(1e-6,x));};
    // Pearson correlation excludes each channel's DC component.
    lr-=sum[0]*sum[1]/frames;
    const double varL=std::max(0.,energy[0]-sum[0]*sum[0]/frames);
    const double varR=std::max(0.,energy[1]-sum[1]*sum[1]/frames);
    const double scale=std::sqrt(varL*varR);
    const Json out={{"sample_peak_dbfs",{db(peak[0]),db(peak[1])}},
                    {"rms_dbfs",{db(std::sqrt(energy[0]/frames)),db(std::sqrt(energy[1]/frames))}},
                    {"clipped_samples",clipped},{"longest_silence_ms",pause*1000./rate},
                    {"lr_correlation",scale>0?Json(std::clamp(lr/scale,-1.,1.)):Json(nullptr)}};
    std::cout<<("UW_AUDIO "+out.dump()+"\n");
}
} // namespace undertow
