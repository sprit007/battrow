// SPDX-License-Identifier: GPL-3.0-only
// Battery-only protocol implementation. See SOURCES.md for attribution.
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <cstddef>
namespace battery {
using Byte = std::uint8_t;
template<class T> unsigned sum(const T& bytes, std::size_t first, std::size_t last) {
    unsigned n = 0;
    for (auto i = first; i < last; ++i) n += bytes[i];
    return n & 255u;
}
inline std::array<Byte, 33> mouse_request() {
    std::array<Byte, 33> p{};
    p[0]=5; p[1]=0x24; p[2]=0xfa; p[3]=0x48;
    return p;
}
// Direct port of Pegasus Control src/research.rs::interpolated_percent.
// This is a voltage-derived display percentage, not measured state of charge.
inline std::optional<int> mouse_percent(unsigned raw) {
    if(raw==0 || raw==50) return {};
    const unsigned scaled=raw*990u; // mV times 240, exact
    constexpr unsigned volts[]={3200,3400,3500,3700,3800,3900,4000,4100,4200};
    if(scaled<volts[0]*240u) return {};
    if(scaled>=volts[8]*240u) return 100;
    for(unsigned i=0;i<8;++i){
        const unsigned low=volts[i]*240u, high=volts[i+1]*240u;
        if(scaled<=high){
            const unsigned width=high-low;
            const unsigned pct=20+i*10+((scaled-low)*10+width/2)/width;
            return int(pct>99?99:pct);
        }
    }
    return {};
}
inline std::optional<int> mouse_reply(const Byte* p, std::size_t n) {
    if (n != 33 || p[0]!=5 || p[2]!=0xfa || p[3]!=0x48 ||
        p[6]!=0 || p[7]>1 || p[8]!=1 || p[9]!=0xfb || p[10]!=7) return {};
    for (std::size_t i=11;i<n;++i) if(p[i]) return {};
    unsigned check = sum(p,2,8);
    if (p[1] != (check ^ 0x66u) && p[1] != (((check+256u-p[7])&255u)^0x66u)) return {};
    unsigned raw = unsigned(p[4]) | (unsigned(p[5])<<8);
    if (raw==0 || raw==50 || raw*990u < 2500u*240u || raw*990u > 4500u*240u) return {};
    return mouse_percent(raw);
}
inline std::array<Byte,20> keyboard_request(bool alternate=false) {
    std::array<Byte,20> p{};
    p[0]=0x13; p[1]=0x4a; p[2]=alternate?1:0;
    p[19]=Byte(sum(p,0,19));
    return p;
}
inline std::optional<int> keyboard_reply(const Byte* p, std::size_t n) {
    if(n!=20 || p[0]!=0x13 || (p[1]&0x7f)!=0x4a ||
       p[19]!=sum(p,0,19) || p[5]<1 || p[5]>100) return {};
    // Battery only: refuse charging/cabled and unknown status flags.
    if(p[6]!=0x01) return {};
    return int(p[5]);
}
}
