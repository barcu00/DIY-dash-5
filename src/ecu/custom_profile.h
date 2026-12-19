#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "ecu/can_profile.h"

// User-defined CAN profile ("CUSTOM"): up to 16 frames and 48 signals,
// linear values and single-bit flags, 11- or 29-bit IDs. Stored in NVS
// (~1.6 KB), edited on the dash or on the web page, and turned into a
// normal CanProfile for the decoder by CustomProfileRuntime.
enum class CustomSignalKind : uint8_t {
    Value,
    Flag,
};

struct CustomFrame {
    uint32_t id = 0x100U;
    bool extended = false;
    uint8_t dlc = 8U;
};

struct CustomSignal {
    uint8_t frame = 0U;  // index into CustomCanProfile::frames
    uint8_t parameter = 0U;  // ParameterId
    uint8_t byte_offset = 0U;
    RawType raw_type = RawType::Unsigned8;
    ByteOrder byte_order = ByteOrder::Little;
    CustomSignalKind kind = CustomSignalKind::Value;
    uint8_t bit = 0U;           // flags: bit inside the field
    bool inverted = false;      // flags: active when the bit is 0
    uint16_t timeout_ms = 500U;
    float scale = 1.0f;
    float offset = 0.0f;
    float minimum = -100000.0f;
    float maximum = 100000.0f;
};

struct CustomCanProfile {
    static constexpr uint32_t kVersion = 1U;
    static constexpr std::size_t kMaxFrames = 16U;
    static constexpr std::size_t kMaxSignals = 48U;
    static constexpr std::size_t kMaxSignalsPerFrame = 24U;  // decoder limit
    static constexpr const char* kId = "custom";

    uint32_t version = kVersion;
    std::array<char, 24> name{{'C', 'U', 'S', 'T', 'O', 'M'}};
    uint32_t bitrate = 500000U;
    uint8_t frame_count = 0U;
    uint8_t signal_count = 0U;
    std::array<CustomFrame, kMaxFrames> frames{};
    std::array<CustomSignal, kMaxSignals> signals{};
};

// Returns false and a short English message for the first problem found.
bool validateCustomProfile(const CustomCanProfile& profile, char* error, std::size_t capacity);
// Copies a built-in profile. Signals the custom format cannot express
// (multi-bit flags, multiplexed frames) are skipped; returns their count.
std::size_t copyProfileToCustom(const CanProfile& source, CustomCanProfile& target);
// Adds a frame (or returns the existing one) for an ID; -1 when full.
int customFrameIndex(CustomCanProfile& profile, uint32_t id, bool extended, uint8_t dlc);
// Moves one signal to the frame with this ID (created when needed) and
// drops frames left without signals. False when 16 frames are in use.
bool moveCustomSignal(CustomCanProfile& profile, std::size_t signal, uint32_t id, bool extended);
bool removeCustomSignal(CustomCanProfile& profile, std::size_t signal);
// Appends a signal on the same frame as `like` (or 0x100); false when full.
bool addCustomSignal(CustomCanProfile& profile, std::size_t like);
void compactCustomFrames(CustomCanProfile& profile);

// Decoder view of a custom profile. Lives in PSRAM; rebuilt on change.
class CustomProfileRuntime {
public:
    bool build(const CustomCanProfile& source);
    const CanProfile& profile() const { return profile_; }

private:
    CanProfile profile_{};
    std::array<char, 24> name_{};
    std::array<CanFrameDefinition, CustomCanProfile::kMaxFrames> frames_{};
    std::array<CanSignalDefinition, CustomCanProfile::kMaxSignals> signals_{};
};
