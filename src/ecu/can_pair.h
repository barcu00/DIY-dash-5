#pragma once
#include <cstring>
#include "settings/app_config.h"
#include "ecu/can_profile_registry.h"
#include "ecu/ecu_can_decoder.h"

inline bool chassisProfile(const CanProfile* p) {
    return p && (!std::strcmp(p->id, "bmw_e46_can") || !std::strcmp(p->id, "bmw_e90_can") ||
        !std::strcmp(p->id, "bmw_f_engine_can") || !std::strncmp(p->id, "bmw_f30_", 8));
}

inline bool allowedEcu(const CanProfile* p, unsigned mode) {
    if (!p) return true;
    if (!mode) return true; // retained single-profile configurations
    if (mode == 3) return p->uds != nullptr;
    if (mode == 4) return !std::strcmp(p->id, "custom");
    return !chassisProfile(p) && !p->uds && std::strcmp(p->id, "custom");
}

// Two interpretations of the same stock powertrain frames, not two
// transmitters. Keep both readings separate (e.g. clutch polarity).
inline bool stockE46(const CanProfile* a,const CanProfile* b) {
    return a && b && !std::strcmp(a->id,"bmw_e46_can") &&
           !std::strcmp(b->id,"bmw_ms43_stock");
}

inline const char* busError(const AppConfig& c, const CanProfile* custom = nullptr) {
    auto* a = CanProfileRegistry::find(c.bus.chassis.data());
    auto* b = CanProfileRegistry::find(c.can.profile_id.data());
    if (custom && !std::strcmp(c.can.profile_id.data(), "custom")) b = custom;
    if (c.bus.mode > 4 || c.bus.priority > 2) return "Invalid CAN mode";
    if (!a && std::strcmp(c.bus.chassis.data(), "none")) return "Unknown chassis";
    if (!b && std::strcmp(c.can.profile_id.data(), "none")) return "Unknown ECU";
    if (a && (!chassisProfile(a) || (c.bus.mode != 1 && c.bus.mode != 4)))
        return "Select PT-CAN or Custom for chassis";
    if (!allowedEcu(b,c.bus.mode)) return "ECU incompatible with connection";
    if (!c.mapping.valid(b)) return "Invalid receive IDs";
    if (!a) return nullptr;
    if (c.can.bitrate != a->default_bitrate) return "Chassis requires 500 kbit/s";
    if (!b) return nullptr;
    // A standalone ECU can be configured externally for 500 kbit/s.
    if (!std::strcmp(b->id,"custom") && b->default_bitrate != c.can.bitrate)
        return "CUSTOM bitrate mismatch";
    for (size_t i=0; i<a->frame_count; ++i)
        for (size_t j=0; j<b->frame_count; ++j)
            if (a->frames[i].extended == b->frames[j].extended &&
                a->frames[i].can_id == c.mapping.resolve(b->frames[j]) &&
                !(stockE46(a,b) && a->frames[i].can_id == b->frames[j].can_id))
                return "CAN ID conflict - remap ECU";
    return nullptr;
}

// Owned by App in PSRAM. All decoder tables referenced here outlive this view.
struct CanPair {
    EcuCanDecoder first{nullptr}, second{nullptr};
    VehicleState chassis{}, ecu{};
    CanProfile combined{};
    CanFrameDefinition frames[40]{};
    uint32_t ttl[2][parameterCount()]{};
    uint8_t priority = 0;
    bool enabled = false, shared = false;

    const CanProfile* profile() const { return enabled ? &combined : nullptr; }

    const char* configure(const AppConfig& c) {
        enabled = false;
        chassis.reset(DataSource::Can);
        ecu.reset(DataSource::Can);
        first.selectProfile(nullptr);
        second.selectProfile(nullptr);
        if (auto* error = busError(c)) return error;
        auto* a = CanProfileRegistry::find(c.bus.chassis.data());
        auto* b = CanProfileRegistry::find(c.can.profile_id.data());
        if (!a && !b) return nullptr;
        shared = stockE46(a,b);
        first.selectProfile(a);
        second.selectProfile(b);
        second.setMapping(c.mapping);
        priority = c.bus.priority;
        combined = b ? *b : *a;
        combined.frames = frames;
        combined.frame_count = 0;
        for (const auto* p : {a,b}) {
            if (!p) continue;
            for (size_t i=0; i<p->frame_count; ++i) {
                auto f = p->frames[i];
                if (p == b) {
                    const auto id = c.mapping.resolve(f);
                    if (id == CanIdMapping::Disabled) continue;
                    f.can_id = uint32_t(id);
                }
                if (combined.frame_count >= 40) return "Too many CAN frames";
                frames[combined.frame_count++] = f;
            }
        }
        for (size_t i=0; i<parameterCount(); ++i) {
            ttl[0][i] = first.timeoutFor(ParameterId(i));
            ttl[1][i] = second.timeoutFor(ParameterId(i));
        }
        enabled = true;
        return nullptr;
    }

    uint8_t accept(const CanFrame& f, uint32_t now) {
        if (!enabled) return 0;
        const bool ca=first.decode(f,chassis,now);
        if (ca && !shared) return 1;
        const bool cb=second.decode(f,ecu,now);
        return ca ? (cb ? 4 : 1) : (cb ? 2 : 0);
    }
    void merge(uint32_t now, VehicleState& result) {
        chassis.invalidateStale(now,ttl[0]);
        ecu.invalidateStale(now,ttl[1]);
        for (size_t i=0; i<parameterCount(); ++i) {
            const auto id = ParameterId(i);
            const auto& a = chassis.get(id);
            const auto& b = ecu.get(id);
            const bool preferA = priority == 1 || (!priority &&
                (id == ParameterId::Speed || id == ParameterId::Rpm ||
                 (id >= ParameterId::WheelSpeedLf && id <= ParameterId::WheelSpeedRr)));
            const auto& value = a.valid && (preferA || !b.valid) ? a : b;
            if (value.valid) result.set(id,value.value,value.updated_ms);
            else result.invalidate(id);
        }
    }
};
