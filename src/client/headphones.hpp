#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>
#include <xmmintrin.h>

namespace undertow::ears {
// See tools/bake_ears.py and content/audio/CREDITS.txt for the measured
// responses, their licence, and the spherical sampling convention.
inline constexpr int taps=48,history=96;
using Kernel=std::array<std::array<float,history>,2>;

class Field {
    static constexpr int elevations=13,azimuths=37;
    struct Pair {
        float lag;
        float ear[2][taps]; // near and far ears before propagation delay
    };
    static_assert(sizeof(Pair)==sizeof(float)*(1+2*taps));
    std::vector<Pair> table;
public:
    void load(const std::filesystem::path& path) {
        std::ifstream input(path,std::ios::binary);
        constexpr std::array<std::uint32_t,5> expected{0x31455755u,48000,elevations,azimuths,taps};
        std::array<std::uint32_t,5> header{};
        if(!input.read(reinterpret_cast<char*>(header.data()),sizeof(header)) || header!=expected)
            throw std::runtime_error("Missing or invalid headphone data in "+path.string());
        table.resize(elevations*azimuths);
        if(!input.read(reinterpret_cast<char*>(table.data()),sizeof(Pair)*table.size()) || input.peek()!=EOF)
            throw std::runtime_error("Wrong size for headphone data");
        for(const auto& pair:table) {
            if(!(pair.lag>=0 && pair.lag<=44))throw std::runtime_error("Invalid interaural delay");
            for(const auto& ear:pair.ear)for(float x:ear)
                if(!(std::abs(x)<=4))throw std::runtime_error("Invalid headphone response");
        }
    }
    bool ready() const {return !table.empty();}

    // Listener coordinates are right, up, forward. Interpolate spectral
    // shape and delay separately. Blending the measured, unaligned taps
    // would cancel high frequencies between neighbouring directions.
    Kernel response(glm::vec3 unit) const {
        const float elevation=std::asin(std::clamp(unit.y,-1.f,1.f));
        const float azimuth=std::atan2(std::abs(unit.x),unit.z);
        const float x=std::clamp(azimuth*11.4591559f,0.f,float(azimuths-1));
        const float y=std::clamp(6+elevation*3.81971863f,0.f,float(elevations-1));
        const int col=std::min(int(x),azimuths-2),row=std::min(int(y),elevations-2);
        const auto* a=&table[row*azimuths+col];
        const auto* b=a+azimuths;
        auto value=[&](float a0,float a1,float b0,float b1) {
            const float u=x-col,v=y-row;
            const float lower=a0+(a1-a0)*u,upper=b0+(b1-b0)*u;
            return lower+(upper-lower)*v;
        };
        const float delay=value(a[0].lag,a[1].lag,b[0].lag,b[1].lag);
        const int whole=int(delay);
        const float t=delay-whole;
        // Third-order Lagrange interpolation with one sample of common lag.
        const float fraction[4]={-t*(1-t)*(2-t)/6,(1+t)*(1-t)*(2-t)/2,
                                 (1+t)*t*(2-t)/2,-(1+t)*t*(1-t)/6};
        Kernel out{};
        const int nearEar=unit.x>0?1:0;
        for(int j=0;j<taps;++j) {
            auto coefficient=[&](int ear) {
                return value(a[0].ear[ear][j],a[1].ear[ear][j],b[0].ear[ear][j],b[1].ear[ear][j]);
            };
            out[nearEar][j+1]=coefficient(0);
            const float far=coefficient(1);
            for(int k=0;k<4;++k)out[1-nearEar][j+whole+k]+=fraction[k]*far;
        }
        return out;
    }
};

// A short sound remains at its world origin while the listener turns.
// A four-millisecond crossfade keeps each change continuous, including
// when an audio block ends partway through an earlier turn.
class Source {
    static constexpr unsigned blend=192;
    Kernel current{},increment{},target{};
    std::array<float,2*history> samples{};
    glm::vec3 last{};
    glm::vec2 lows{},width{},targetWidth{},rear{};
    float air{1},targetAir{1};
    unsigned head{},remaining{};
public:
    glm::vec3 origin{};
    bool active{};
    void aim(const Field& field,glm::vec3 delta,float yaw,float pitch) {
        const float x=std::cos(yaw)*delta.x+std::sin(yaw)*delta.z;
        const float z=std::sin(yaw)*delta.x-std::cos(yaw)*delta.z;
        const float length=glm::length(delta);
        const auto direction=length<.001f?glm::vec3(0,0,1):
            glm::vec3(x,std::cos(pitch)*delta.y-std::sin(pitch)*z,
                      std::cos(pitch)*z+std::sin(pitch)*delta.y)/length;
        if(glm::dot(direction,last)>.99999f)return;
        target=field.response(direction);
        // Most of a foot plant's energy sits below the pinna notches.
        // Widen only that band so the bearing survives the rain without
        // multiplying the large measured differences at high frequencies.
        const float side=.55f*direction.x;
        targetWidth={std::sqrt(1.f-side)-1.f,std::sqrt(1.f+side)-1.f};
        targetAir=1.f-.316f*std::max(0.f,-direction.z);
        if(last==glm::vec3{}) {current=target;width=targetWidth;air=targetAir;}
        else {
            for(int c=0;c<2;++c)for(int j=0;j<history;++j)
                increment[c][j]=(target[c][j]-current[c][j])*(1.f/blend);
            remaining=blend;
        }
        last=direction;
    }
    glm::vec2 process(float input) {
        head=head==0?history-1:head-1;
        samples[head]=samples[head+history]=input;
        const float* row=samples.data()+head;
        // End on the exact target. Accumulated rounding errors leave
        // tiny residuals on taps that should be silent after a turn.
        if(remaining) {
            --remaining;
            if(!remaining)current=target;
        }
        // Both desktop targets are x86-64. Accumulate four independent
        // taps at a time. Retain a single summation order across turns.
        __m128 sums[2]={_mm_setzero_ps(),_mm_setzero_ps()};
        for(int i=0;i<history;i+=4) {
            const auto source=_mm_loadu_ps(row+i);
            for(int c=0;c<2;++c) {
                auto w=_mm_loadu_ps(&current[c][i]);
                if(remaining) {
                    w=_mm_add_ps(w,_mm_loadu_ps(&increment[c][i]));
                    _mm_storeu_ps(&current[c][i],w);
                }
                sums[c]=_mm_add_ps(sums[c],_mm_mul_ps(w,source));
            }
        }
        glm::vec2 value{};
        for(int c=0;c<2;++c) {
            float v[4];
            _mm_storeu_ps(v,sums[c]);
            value[c]=(v[0]+v[1])+(v[2]+v[3]);
        }
        width+=(targetWidth-width)*.019f;
        air+=(targetAir-air)*.019f;
        lows+=.115f*(value-lows);
        rear+=air*(value-rear);
        return rear+width*lows;
    }
};
} // namespace undertow::ears
