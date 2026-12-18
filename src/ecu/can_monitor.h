#pragma once
#include "can/can_frame.h"
#include <cstdint>

struct CanMonitor {
    struct Row {
        uint32_t id = 0, count = 0, last = 0, period = 0;
        uint32_t start = 0, samples = 0, rate = 0;
        uint8_t match = 0, dlc = 0;
        bool ext = false;
        uint32_t hz(uint32_t now) const {
            if (now-last >= 2000) return 0;
            if (rate) return rate;
            return period ? (1000U+period/2)/period : 0;
        }
    };
    Row rows[96]{};
    unsigned used = 0;
    uint32_t overflow = 0, total = 0;
    void observe(const CanFrame& f, uint8_t source, uint32_t now) {
        ++total;
        unsigned i=0;
        while (i<used && (rows[i].id!=f.id || rows[i].ext!=f.extended)) ++i;
        if (i==96) { ++overflow; return; }
        if (i==used) { rows[i] = {}; ++used; }
        auto& r=rows[i];
        const uint32_t dt=now-r.last;
        // The driver drains multiple queued frames at one timestamp. Use
        // a count window, with the first interval only as a startup estimate.
        if (!r.count || dt>=2000) {
            r.start=now; r.samples=0; r.period=0; r.rate=0;
        } else {
            if (dt && !r.period) r.period=dt;
            ++r.samples;
            const uint32_t elapsed=now-r.start;
            if (elapsed>=500) {
                r.rate=(1000U*r.samples+elapsed/2)/elapsed;
                r.start=now; r.samples=0;
            }
        }
        r.id=f.id; r.ext=f.extended; r.dlc=f.dlc; r.last=now; ++r.count; r.match=source;
    }
};
