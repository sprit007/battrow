// SPDX-License-Identifier: GPL-3.0-only
#pragma once
namespace battery {
constexpr int unavailable=-1;
constexpr int absent=-2;
// A single timeout can occur even on a connected device. Do not flicker.
// Receiver physically absent -> hide immediately; two failed polls -> hide.
// Success always makes the icon appear promptly, even after a long absence.
struct PresenceTracker {
    int level=unavailable;
    unsigned misses=0;
    int observe(int reading) {
        if(reading>=0 && reading<=100){level=reading;misses=0;}
        else if(reading==absent){level=unavailable;misses=0;}
        else {if(misses<2)++misses;if(misses>=2)level=unavailable;}
        return level;
    }
};
}
