// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
namespace horizontal {
constexpr std::uint64_t anchor_delay_ms=250;
constexpr std::uint64_t missing_anchor_ms=750;
constexpr std::uint64_t gap_scan_ms=750;
// Debounce each new measurement; a shell interaction or missing measurement
// interrupts the candidate streak, not the last accepted anchor.
struct StableAnchor {
    long accepted=0, candidate=0;
    std::uint64_t since=0, missingSince=0;
    bool missing=false;
    long observe(long measured,bool frozen,std::uint64_t now){
        if(frozen){candidate=0;missing=false;return accepted;}
        if(measured<=0){
            candidate=0;
            if(!missing){missing=true;missingSince=now;}
            else if(now-missingSince>=missing_anchor_ms)accepted=0;
            return accepted;
        }
        missing=false;
        if(!accepted){accepted=measured;candidate=0;return accepted;}
        if(measured==accepted){candidate=0;return accepted;}
        if(measured!=candidate){candidate=measured;since=now;}
        else if(now-since>=anchor_delay_ms){accepted=measured;candidate=0;}
        return accepted;
    }
};
// Different accepted anchor means a fresh placement is needed, even when
// the old strip still fits (e.g. a microphone icon has disappeared).
inline bool keep_slot(bool fits,bool known,long right,long accepted,bool frozen){
    return fits && (frozen || (known && right==accepted));
}
// Rightward moves of an adjacent strip reclaim space released by the
// notification area itself. Never fast-move left into unrelated taskbar
// buttons or move a strip that was originally shifted to avoid an obstacle.
inline bool reclaim_tray_space(bool fits,bool known,bool frozen,long right,long accepted,
                               long oldEnd,long gap){
    return fits && known && !frozen && accepted>0 && right>accepted && oldEnd==accepted-gap;
}
// With no reliable legacy tray anchor, accept a new UIA position only after
// two separate successful scans agree. Repeated reads of the same cached
// scan must never act as confirmation.
struct StableGap {
    long candidate=0;
    std::uint64_t sample=0;
    bool pending=false;
    void reset(){pending=false;}
    bool observe(long right,std::uint64_t generation,bool valid){
        if(!valid){reset();return false;}
        if(generation==sample)return false;
        sample=generation;
        if(pending && candidate==right){pending=false;return true;}
        candidate=right;pending=true;return false;
    }
};
}
