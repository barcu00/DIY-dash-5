#include "ecu/custom_profile.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "telemetry/parameter_id.h"

namespace {
std::size_t widthOf(RawType type) {
    switch (type) {
        case RawType::Unsigned8:
        case RawType::Signed8: return 1U;
        case RawType::Unsigned16:
        case RawType::Signed16: return 2U;
        case RawType::Unsigned32:
        case RawType::Signed32: return 4U;
    }
    return 0U;
}

bool fail(char* error, std::size_t capacity, const char* format, unsigned index) {
    if (error != nullptr && capacity > 0U) std::snprintf(error, capacity, format, index);
    return false;
}

// Single set bit -> its index, else -1.
int singleBit(uint32_t mask) {
    if (mask == 0U || (mask & (mask - 1U)) != 0U) return -1;
    int bit = 0;
    while ((mask >> bit) != 1U) ++bit;
    return bit;
}
}  // namespace

bool validateCustomProfile(const CustomCanProfile& p, char* error, std::size_t capacity) {
    if (p.version != CustomCanProfile::kVersion) return fail(error, capacity, "Unknown profile version%.0u", 0U);
    if (p.frame_count > CustomCanProfile::kMaxFrames) return fail(error, capacity, "Too many frames%.0u", 0U);
    if (p.signal_count > CustomCanProfile::kMaxSignals) return fail(error, capacity, "Too many signals%.0u", 0U);
    if (p.bitrate != 125000U && p.bitrate != 250000U && p.bitrate != 500000U && p.bitrate != 1000000U)
        return fail(error, capacity, "Unsupported bitrate%.0u", 0U);
    std::array<uint8_t, CustomCanProfile::kMaxFrames> per_frame{};
    for (std::size_t i = 0U; i < p.frame_count; ++i) {
        const CustomFrame& frame = p.frames[i];
        if (frame.dlc < 1U || frame.dlc > 8U) return fail(error, capacity, "Frame %u: DLC must be 1-8", i + 1U);
        if (frame.id > (frame.extended ? 0x1FFFFFFFU : 0x7FFU))
            return fail(error, capacity, "Frame %u: CAN ID out of range", i + 1U);
        for (std::size_t j = 0U; j < i; ++j)
            if (p.frames[j].id == frame.id && p.frames[j].extended == frame.extended)
                return fail(error, capacity, "Frame %u: duplicate CAN ID", i + 1U);
    }
    for (std::size_t i = 0U; i < p.signal_count; ++i) {
        const CustomSignal& s = p.signals[i];
        const unsigned n = static_cast<unsigned>(i + 1U);
        if (s.frame >= p.frame_count) return fail(error, capacity, "Signal %u: no such frame", n);
        if (s.parameter >= parameterCount()) return fail(error, capacity, "Signal %u: unknown parameter", n);
        const std::size_t width = widthOf(s.raw_type);
        if (width == 0U || s.byte_offset + width > p.frames[s.frame].dlc)
            return fail(error, capacity, "Signal %u: bytes outside the frame", n);
        if (s.kind == CustomSignalKind::Flag) {
            if (s.bit >= width * 8U) return fail(error, capacity, "Signal %u: bit outside the field", n);
        } else if (s.kind == CustomSignalKind::Value) {
            if (!std::isfinite(s.scale) || s.scale == 0.0f || !std::isfinite(s.offset))
                return fail(error, capacity, "Signal %u: invalid scale or offset", n);
            if (!(s.minimum < s.maximum)) return fail(error, capacity, "Signal %u: minimum must be below maximum", n);
        } else {
            return fail(error, capacity, "Signal %u: unknown kind", n);
        }
        if (s.timeout_ms < 50U) return fail(error, capacity, "Signal %u: timeout below 50 ms", n);
        if (++per_frame[s.frame] > CustomCanProfile::kMaxSignalsPerFrame)
            return fail(error, capacity, "Frame %u: more than 24 signals", s.frame + 1U);
    }
    return true;
}

int customFrameIndex(CustomCanProfile& profile, uint32_t id, bool extended, uint8_t dlc) {
    for (std::size_t i = 0U; i < profile.frame_count; ++i)
        if (profile.frames[i].id == id && profile.frames[i].extended == extended)
            return static_cast<int>(i);
    if (profile.frame_count >= CustomCanProfile::kMaxFrames) return -1;
    profile.frames[profile.frame_count] = {id, extended, dlc};
    return static_cast<int>(profile.frame_count++);
}

void compactCustomFrames(CustomCanProfile& profile) {
    std::array<int, CustomCanProfile::kMaxFrames> remap{};
    uint8_t kept = 0U;
    for (std::size_t f = 0U; f < profile.frame_count; ++f) {
        bool used = false;
        for (std::size_t s = 0U; s < profile.signal_count && !used; ++s) used = profile.signals[s].frame == f;
        remap[f] = used ? kept : -1;
        if (used) profile.frames[kept++] = profile.frames[f];
    }
    for (std::size_t s = 0U; s < profile.signal_count; ++s)
        profile.signals[s].frame = static_cast<uint8_t>(remap[profile.signals[s].frame]);
    profile.frame_count = kept;
}

bool moveCustomSignal(CustomCanProfile& profile, std::size_t signal, uint32_t id, bool extended) {
    if (signal >= profile.signal_count) return false;
    const uint8_t dlc = profile.frames[profile.signals[signal].frame].dlc;
    const int frame = customFrameIndex(profile, id, extended, dlc);
    if (frame < 0) return false;
    profile.signals[signal].frame = static_cast<uint8_t>(frame);
    compactCustomFrames(profile);
    return true;
}

bool removeCustomSignal(CustomCanProfile& profile, std::size_t signal) {
    if (signal >= profile.signal_count) return false;
    for (std::size_t s = signal + 1U; s < profile.signal_count; ++s) profile.signals[s - 1U] = profile.signals[s];
    --profile.signal_count;
    compactCustomFrames(profile);
    return true;
}

bool addCustomSignal(CustomCanProfile& profile, std::size_t like) {
    if (profile.signal_count >= CustomCanProfile::kMaxSignals) return false;
    CustomSignal signal{};
    if (like < profile.signal_count) {
        signal.frame = profile.signals[like].frame;
    } else {
        const int frame = customFrameIndex(profile, 0x100U, false, 8U);
        if (frame < 0) return false;
        signal.frame = static_cast<uint8_t>(frame);
    }
    profile.signals[profile.signal_count++] = signal;
    return true;
}

std::size_t copyProfileToCustom(const CanProfile& source, CustomCanProfile& target) {
    target = CustomCanProfile{};
    std::snprintf(target.name.data(), target.name.size(), "%s", source.name);
    target.bitrate = source.default_bitrate;
    // Diagnostic (UDS) polling is not expressible in CUSTOM.
    std::size_t skipped = source.uds != nullptr ? source.uds->signal_count : 0U;
    for (std::size_t f = 0U; f < source.frame_count; ++f) {
        const CanFrameDefinition& frame = source.frames[f];
        if (frame.discriminator_mask != 0U) {  // multiplexed: not expressible
            skipped += frame.signal_count;
            continue;
        }
        for (std::size_t s = 0U; s < frame.signal_count; ++s) {
            const CanSignalDefinition& definition = frame.signals[s];
            CustomSignal signal{};
            signal.parameter = static_cast<uint8_t>(definition.signal);
            signal.byte_offset = definition.byte_offset;
            signal.raw_type = definition.raw_type;
            signal.byte_order = definition.byte_order;
            signal.timeout_ms = static_cast<uint16_t>(definition.timeout_ms > 65535U ? 65535U : definition.timeout_ms);
            if (definition.kind == CanSignalKind::MaskedFlag) {
                const int bit = singleBit(definition.raw_mask);
                const bool active_one = definition.active_values_mask == (1ULL << 1U);
                const bool active_zero = definition.active_values_mask == 1ULL;
                if (bit < 0 || (!active_one && !active_zero)) {
                    ++skipped;
                    continue;
                }
                signal.kind = CustomSignalKind::Flag;
                signal.bit = static_cast<uint8_t>(bit);
                signal.inverted = active_zero;
            } else if (definition.raw_mask != 0U) {
                ++skipped;  // bit-field values are not expressible in CUSTOM
                continue;
            } else {
                signal.kind = CustomSignalKind::Value;
                signal.scale = definition.scale;
                signal.offset = definition.bias;
                signal.minimum = definition.minimum_native;
                signal.maximum = definition.maximum_native;
            }
            const int index = customFrameIndex(target, frame.can_id, frame.extended, frame.expected_dlc);
            if (index < 0 || target.signal_count >= CustomCanProfile::kMaxSignals) {
                ++skipped;
                continue;
            }
            signal.frame = static_cast<uint8_t>(index);
            target.signals[target.signal_count++] = signal;
        }
    }
    return skipped;
}

bool CustomProfileRuntime::build(const CustomCanProfile& source) {
    if (!validateCustomProfile(source, nullptr, 0U)) return false;
    std::snprintf(name_.data(), name_.size(), "%s", source.name.data());
    std::size_t used = 0U;
    for (std::size_t f = 0U; f < source.frame_count; ++f) {
        CanFrameDefinition& frame = frames_[f];
        frame = CanFrameDefinition{};
        frame.can_id = source.frames[f].id;
        frame.extended = source.frames[f].extended;
        frame.expected_dlc = source.frames[f].dlc;
        frame.signals = signals_.data() + used;
        std::size_t count = 0U;
        for (std::size_t s = 0U; s < source.signal_count; ++s) {
            const CustomSignal& signal = source.signals[s];
            if (signal.frame != f) continue;
            CanSignalDefinition& out = signals_[used + count++];
            out = CanSignalDefinition{};
            out.signal = static_cast<VehicleSignal>(signal.parameter);
            out.byte_offset = signal.byte_offset;
            out.raw_type = signal.raw_type;
            out.byte_order = signal.byte_order;
            out.timeout_ms = signal.timeout_ms;
            if (signal.kind == CustomSignalKind::Flag) {
                out.kind = CanSignalKind::MaskedFlag;
                out.raw_mask = 1UL << signal.bit;
                out.raw_shift = signal.bit;
                out.active_values_mask = signal.inverted ? 1ULL : (1ULL << 1U);
                out.scale = 1.0f;
                out.minimum_native = 0.0f;
                out.maximum_native = 1.0f;
            } else {
                out.kind = CanSignalKind::Linear;
                out.scale = signal.scale;
                out.bias = signal.offset;
                out.minimum_native = signal.minimum;
                out.maximum_native = signal.maximum;
            }
        }
        frame.signal_count = count;
        used += count;
    }
    profile_ = CanProfile{CustomCanProfile::kId, name_.data(), "Custom", "user defined",
                          CanProfileVerification::Experimental, source.bitrate,
                          "", "", "Defined on the dash or the CONFIG web page",
                          frames_.data(), source.frame_count};
    return true;
}
