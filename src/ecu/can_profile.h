#pragma once

#include <cstddef>
#include <cstdint>

#include "telemetry/parameter_id.h"

enum class ByteOrder : uint8_t {
    Little,
    Big,
};

enum class RawType : uint8_t {
    Unsigned8,
    Signed8,
    Unsigned16,
    Signed16,
    Unsigned32,
    Signed32,
};

enum class CanProfileVerification : uint8_t {
    Verified,
    Experimental,
};

enum class CanSignalKind : uint8_t {
    Linear,
    MaskedFlag,
};

struct CanSignalDefinition {
    VehicleSignal signal;
    uint8_t byte_offset;
    RawType raw_type;
    ByteOrder byte_order;
    float scale;
    float bias;
    float minimum_native;
    float maximum_native;
    uint32_t timeout_ms;
    CanSignalKind kind = CanSignalKind::Linear;
    uint32_t raw_mask = 0U;
    uint8_t raw_shift = 0U;
    uint64_t active_values_mask = 0U;
};

struct CanFrameDefinition {
    uint32_t can_id;
    bool extended;
    uint8_t expected_dlc;
    uint8_t discriminator_offset;
    uint16_t discriminator_mask;
    uint16_t discriminator_value;
    const CanSignalDefinition* signals;
    std::size_t signal_count;
};

// One source data identifier copied into the dynamic DID (UDS 0x2C 01).
struct UdsRecord {
    uint16_t did;
    uint8_t length;
};

// Active diagnostic polling (UDS over ISO-TP, BMW extended addressing:
// the first data byte of every frame is the target/source address).
// Sequence: 10 03, 2C 03 <dyn>, 2C 01 <dyn> <records>, then 22 <dyn>
// repeatedly. `signals` decode the response data after "62 <dyn hi> <dyn lo>"
// (byte_offset indexes that data, records concatenated in order).
struct UdsPollSpec {
    uint32_t request_id;   // tester -> ECU, e.g. 0x6F1
    uint32_t response_id;  // ECU -> tester, e.g. 0x612
    uint8_t target_address;  // first byte of requests, e.g. 0x12 (DME/DDE)
    uint8_t tester_address;  // first byte of responses, e.g. 0xF1
    uint16_t dynamic_did;    // e.g. 0xF300
    const UdsRecord* records;
    std::size_t record_count;
    const CanSignalDefinition* signals;
    std::size_t signal_count;
    uint16_t poll_interval_ms;
    // Read one identifier per request, no session change or dynamic DID.
    // Each record has one matching signal with byte_offset zero.
    bool individual_reads = false;
};

struct CanProfile {
    const char* id;
    const char* name;
    const char* family;
    const char* protocol_version;
    CanProfileVerification verification;
    uint32_t default_bitrate;
    const char* source_url;
    const char* source_revision;
    const char* provenance_note;
    const CanFrameDefinition* frames;
    std::size_t frame_count;
    // Non-null: the profile polls the ECU instead of (or besides) listening.
    // Requires a transmitting CAN controller.
    const UdsPollSpec* uds = nullptr;
    int32_t base_id = -1;
};
