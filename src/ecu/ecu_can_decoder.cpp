#include "ecu_can_decoder.h"

#include <array>
#include <cmath>
#include <cstring>

EcuCanDecoder::EcuCanDecoder(const SignalDefinition* definitions,
                             std::size_t count)
    : definitions_(definitions), count_(definitions == nullptr ? 0U : count) {}

EcuCanDecoder::EcuCanDecoder(const CanProfile* profile) : profile_(profile) {}

bool EcuCanDecoder::decode(const CanFrame& frame, VehicleState& state,
                           uint32_t now_ms) const {
    if (frame.id > (frame.extended ? 0x1fffffffU : 0x7ffU) || frame.remote || frame.dlc > sizeof(frame.data)) {
        return false;
    }

    if (profile_ != nullptr) {
        for (std::size_t frame_index = 0U;
             frame_index < profile_->frame_count; ++frame_index) {
            const CanFrameDefinition& candidate = profile_->frames[frame_index];
            if (mapping_.resolve(candidate) != frame.id ||
                candidate.extended != frame.extended ||
                candidate.expected_dlc != frame.dlc) {
                continue;
            }

            if (candidate.discriminator_mask != 0U) {
                if (candidate.discriminator_offset >= frame.dlc) {
                    continue;
                }
                uint16_t discriminator = frame.data[candidate.discriminator_offset];
                if (candidate.discriminator_mask > 0xFFU) {
                    if (candidate.discriminator_offset + 1U >= frame.dlc) {
                        continue;
                    }
                    discriminator |= static_cast<uint16_t>(
                        frame.data[candidate.discriminator_offset + 1U]) << 8U;
                }
                if ((discriminator & candidate.discriminator_mask) !=
                    candidate.discriminator_value) {
                    continue;
                }
            }

            return decodeSignals(candidate.signals, candidate.signal_count,
                                 frame.data, frame.dlc, state, now_ms);
        }
        return false;
    }

    bool decoded = false;
    for (std::size_t i = 0; i < count_; ++i) {
        const SignalDefinition& definition = definitions_[i];
        if (definition.can_id != frame.id || definition.extended != frame.extended) {
            continue;
        }

        const std::size_t width = rawWidth(definition.raw_type);
        if (width == 0U || definition.byte_offset > frame.dlc ||
            width > static_cast<std::size_t>(frame.dlc - definition.byte_offset)) {
            continue;
        }

        const float raw = readRaw(frame.data + definition.byte_offset,
                                  definition.raw_type, definition.byte_order);
        state.set(definition.signal, raw * definition.scale + definition.bias,
                  now_ms);
        decoded = true;
    }
    return decoded;
}

bool EcuCanDecoder::decodeSignals(const CanSignalDefinition* signals,
                                  std::size_t count, const uint8_t* data,
                                  std::size_t length, VehicleState& state,
                                  uint32_t now_ms) {
    if (signals == nullptr || data == nullptr) return false;
    // Structural problems (bad definition, short payload) reject the
    // whole frame. A single implausible value only invalidates its
    // own signal: one sensor fault must not blank co-packed channels
    // such as oil pressure or coolant temperature.
    struct StagedValue {
        VehicleSignal signal;
        float value;
        bool plausible;
    };
    constexpr std::size_t kMaximumSignalsPerFrame = 24U;
    if (count > kMaximumSignalsPerFrame) {
        return false;
    }
    std::array<StagedValue, kMaximumSignalsPerFrame> staged{};
    for (std::size_t signal_index = 0U;
         signal_index < count; ++signal_index) {
        const CanSignalDefinition& definition =
            signals[signal_index];
        const std::size_t width = rawWidth(definition.raw_type);
        if (width == 0U || definition.byte_offset > length ||
            width > static_cast<std::size_t>(
                        length - definition.byte_offset)) {
            return false;
        }
        const uint8_t* raw_data =
            data + definition.byte_offset;
        float value = 0.0f;
        if (definition.kind == CanSignalKind::MaskedFlag) {
            const std::size_t width_bits = width * 8U;
            const uint32_t width_mask = width == sizeof(uint32_t)
                ? UINT32_MAX
                : (1U << width_bits) - 1U;
            if (definition.raw_mask == 0U ||
                (definition.raw_mask & ~width_mask) != 0U ||
                definition.raw_shift >= width_bits ||
                definition.active_values_mask == 0U) {
                return false;
            }
            const uint32_t raw = readUnsigned(
                raw_data, width, definition.byte_order);
            const uint32_t extracted =
                (raw & definition.raw_mask) >> definition.raw_shift;
            if (extracted >= 64U) {
                return false;
            }
            value = (definition.active_values_mask &
                     (1ULL << extracted)) != 0U
                ? 1.0f
                : 0.0f;
        } else if (definition.kind == CanSignalKind::Linear &&
                   definition.raw_mask != 0U) {
            // Bit field inside an unsigned field (e.g. 12-bit value
            // starting at bit 4): (raw & mask) >> shift.
            const std::size_t width_bits = width * 8U;
            const uint32_t width_mask = width == sizeof(uint32_t)
                ? UINT32_MAX
                : (1U << width_bits) - 1U;
            const bool is_unsigned =
                definition.raw_type == RawType::Unsigned8 ||
                definition.raw_type == RawType::Unsigned16 ||
                definition.raw_type == RawType::Unsigned32;
            if (!is_unsigned ||
                (definition.raw_mask & ~width_mask) != 0U ||
                definition.raw_shift >= width_bits) {
                return false;
            }
            const uint32_t raw = readUnsigned(
                raw_data, width, definition.byte_order);
            value = static_cast<float>(
                        (raw & definition.raw_mask) >>
                        definition.raw_shift) *
                        definition.scale +
                    definition.bias;
        } else if (definition.kind == CanSignalKind::Linear) {
            const float raw = readRaw(raw_data, definition.raw_type,
                                      definition.byte_order);
            value = raw * definition.scale + definition.bias;
        } else {
            return false;
        }
        const bool plausible = std::isfinite(value) &&
                               value >= definition.minimum_native &&
                               value <= definition.maximum_native;
        staged[signal_index] = {definition.signal, value, plausible};
    }
    bool committed = false;
    for (std::size_t signal_index = 0U;
         signal_index < count; ++signal_index) {
        const StagedValue& item = staged[signal_index];
        if (item.plausible) {
            state.set(item.signal, item.value, now_ms);
            committed = true;
        } else {
            state.invalidate(item.signal);
        }
    }
    return committed;
}

bool EcuCanDecoder::decodePayload(const uint8_t* data, std::size_t length,
                                  VehicleState& state, uint32_t now_ms) const {
    if (profile_ == nullptr || profile_->uds == nullptr) return false;
    const UdsPollSpec& uds = *profile_->uds;
    if (uds.individual_reads) {
        if (!data || length < 3 || uds.signal_count != uds.record_count) return false;
        const uint16_t did = (uint16_t(data[0]) << 8) | data[1];
        for (size_t i = 0; i < uds.record_count; ++i)
            if (uds.records[i].did == did && length == 2U + uds.records[i].length)
                return decodeSignals(uds.signals + i, 1, data + 2, length - 2, state, now_ms);
        return false;
    }
    return decodeSignals(uds.signals, uds.signal_count, data, length, state,
                         now_ms);
}

void EcuCanDecoder::selectProfile(const CanProfile* profile) {
    mapping_ = {};
    profile_ = profile;
    definitions_ = nullptr;
    count_ = 0U;
}

const CanProfile* EcuCanDecoder::profile() const {
    return profile_;
}

std::size_t EcuCanDecoder::definitionCount() const {
    if (profile_ != nullptr) {
        std::size_t result = 0U;
        for (std::size_t i = 0U; i < profile_->frame_count; ++i) {
            result += profile_->frames[i].signal_count;
        }
        if (profile_->uds != nullptr) result += profile_->uds->signal_count;
        return result;
    }
    return count_;
}

uint32_t EcuCanDecoder::timeoutFor(VehicleSignal signal) const {
    uint32_t timeout_ms = 0U;
    if (profile_ != nullptr) {
        for (std::size_t frame_index = 0U;
             frame_index < profile_->frame_count; ++frame_index) {
            const CanFrameDefinition& frame = profile_->frames[frame_index];
            for (std::size_t signal_index = 0U;
                 signal_index < frame.signal_count; ++signal_index) {
                if (frame.signals[signal_index].signal == signal) {
                    timeout_ms = frame.signals[signal_index].timeout_ms;
                }
            }
        }
        if (profile_->uds != nullptr) {
            for (std::size_t i = 0U; i < profile_->uds->signal_count; ++i) {
                if (profile_->uds->signals[i].signal == signal) {
                    timeout_ms = profile_->uds->signals[i].timeout_ms;
                }
            }
        }
        return timeout_ms;
    }
    for (std::size_t i = 0; i < count_; ++i) {
        if (definitions_[i].signal == signal) {
            timeout_ms = definitions_[i].timeout_ms;
        }
    }
    return timeout_ms;
}

std::size_t EcuCanDecoder::rawWidth(RawType type) {
    switch (type) {
        case RawType::Unsigned8:
        case RawType::Signed8:
            return 1U;
        case RawType::Unsigned16:
        case RawType::Signed16:
            return 2U;
        case RawType::Unsigned32:
        case RawType::Signed32:
            return 4U;
    }
    return 0U;
}

uint32_t EcuCanDecoder::readUnsigned(const uint8_t* data, std::size_t width,
                                     ByteOrder order) {
    uint32_t value = 0U;
    for (std::size_t i = 0; i < width; ++i) {
        const std::size_t source = order == ByteOrder::Little ? i : width - 1U - i;
        value |= static_cast<uint32_t>(data[source]) << (8U * i);
    }
    return value;
}

float EcuCanDecoder::readRaw(const uint8_t* data, RawType type,
                             ByteOrder order) {
    const uint32_t value = readUnsigned(data, rawWidth(type), order);
    switch (type) {
        case RawType::Unsigned8:
            return static_cast<float>(static_cast<uint8_t>(value));
        case RawType::Signed8:
            return static_cast<float>(static_cast<int8_t>(value));
        case RawType::Unsigned16:
            return static_cast<float>(static_cast<uint16_t>(value));
        case RawType::Signed16:
            return static_cast<float>(static_cast<int16_t>(value));
        case RawType::Unsigned32:
            return static_cast<float>(value);
        case RawType::Signed32: {
            int32_t signed_value = 0;
            std::memcpy(&signed_value, &value, sizeof(signed_value));
            return static_cast<float>(signed_value);
        }
    }
    return 0.0f;
}
