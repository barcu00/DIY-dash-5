#pragma once
#include "ecu/can_profile.h"

// Bit 31 identifies extended sources. Disabled is never a legal bus ID.
struct CanIdMapping {
    static constexpr uint32_t Disabled = 0xffffffffU;
    static constexpr unsigned Capacity = 16;
    struct Rule { uint32_t source, target; };
    int32_t offset = 0;
    uint32_t count = 0;
    Rule rules[Capacity]{};

    static uint32_t key(const CanFrameDefinition& f) {
        return f.can_id | (f.extended ? 0x80000000U : 0U);
    }
    int64_t resolve(const CanFrameDefinition& f) const {
        for (unsigned i = 0; i < count && i < Capacity; ++i)
            if (rules[i].source == key(f)) return rules[i].target;
        return int64_t(f.can_id) + offset;
    }
    bool valid(const CanProfile* p) const {
        if (!offset && !count) return true;
        if (offset < -0x1fffffff || offset > 0x1fffffff) return false;
        if (!p || p->uds || !p->frame_count || count > Capacity) return false;
        for (unsigned i = 0; i < count; ++i) {
            bool found = false;
            for (size_t j = 0; j < p->frame_count; ++j)
                found |= key(p->frames[j]) == rules[i].source;
            if (!found) return false;
            for (unsigned j = 0; j < i; ++j)
                if (rules[i].source == rules[j].source) return false;
        }
        for (size_t i = 0; i < p->frame_count; ++i) {
            const auto& f = p->frames[i];
            const auto id = resolve(f);
            if (id == Disabled) continue;
            if (id < 0 || id > (f.extended ? 0x1fffffff : 0x7ff)) return false;
            for (size_t j = 0; j < i; ++j) {
                const auto& g = p->frames[j];
                if (f.extended == g.extended && f.can_id != g.can_id &&
                    id == resolve(g)) return false;
            }
        }
        return true;
    }
};
