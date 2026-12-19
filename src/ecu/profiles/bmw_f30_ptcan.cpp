#include "ecu/profiles/profile_declarations.h"

// BMW F30 (F-series BN2020) PT-CAN broadcast, 11-bit, 500 kbit/s,
// receive-only. Sources: Gauge.S definitions/1-Chassis/F-series-BN2020.json
// (MIT, sorek.uk) cross-checked with dcase808/f-tap can/ptcan.go (RACELOGIC
// F22 mapping). Not verified on an F30 by this project. Petrol (DME) and
// diesel (DDE) share the chassis frames; they differ only in RPM limits.
// The PT-CAN is not on the OBD socket: it needs a tap behind the gateway.
// Wheel speeds (0x254) are left out: the two sources disagree on scaling.
namespace {
constexpr uint32_t kFast = 300U;
constexpr uint32_t kSlow = 2000U;

constexpr CanSignalDefinition field(ParameterId parameter, uint8_t byte_offset,
                                    uint32_t mask, uint8_t shift, float scale,
                                    float bias, float minimum, float maximum,
                                    uint32_t timeout) {
    return {parameter, byte_offset, RawType::Unsigned16, ByteOrder::Little,
            scale, bias, minimum, maximum, timeout, CanSignalKind::Linear,
            mask, shift, 0U};
}

// 2-bit state field in one byte; on when the state is `active`.
constexpr CanSignalDefinition state(ParameterId parameter, uint8_t byte_offset,
                                    uint8_t shift, uint8_t active,
                                    uint32_t timeout) {
    return {parameter, byte_offset, RawType::Unsigned8, ByteOrder::Little,
            1.0f, 0.0f, 0.0f, 1.0f, timeout, CanSignalKind::MaskedFlag,
            static_cast<uint32_t>(0x03U << shift), shift, 1ULL << active};
}

const CanSignalDefinition kAccelerator[] = {
    field(ParameterId::AcceleratorPosition, 2U, 0x0FFFU, 0U, 0.025f, 0.0f,
          0.0f, 100.0f, kFast),
};
const CanSignalDefinition kSpeed[] = {
    {ParameterId::Speed, 2U, RawType::Unsigned16, ByteOrder::Little,
     0.015625f, 0.0f, 0.0f, 350.0f, kFast},
};
const CanSignalDefinition kBattery[] = {
    field(ParameterId::BatteryVoltage, 0U, 0x0FFFU, 0U, 0.015f, 0.0f, 6.0f,
          18.0f, kSlow),
};
// 0x3F9: byte 3 engine state (bits 0-1, 2 = running), clutch (bits 2-3,
// 1 = pressed), idle (bits 6-7, 0 = idle); byte 4 coolant, byte 5 oil,
// byte 6 low nibble gear (5..12 = 1st..8th; N/R/P show no data).
const CanSignalDefinition kEngine[] = {
    {ParameterId::Clt, 4U, RawType::Unsigned8, ByteOrder::Little, 1.0f,
     -48.0f, -40.0f, 150.0f, kSlow},
    {ParameterId::OilTemperature, 5U, RawType::Unsigned8, ByteOrder::Little,
     1.0f, -48.0f, -40.0f, 170.0f, kSlow},
    {ParameterId::Gear, 6U, RawType::Unsigned8, ByteOrder::Little, 1.0f,
     -4.0f, 1.0f, 8.0f, kSlow, CanSignalKind::Linear, 0x0FU, 0U, 0U},
    state(ParameterId::EngineRunning, 3U, 0U, 2U, kSlow),
    state(ParameterId::ClutchPressed, 3U, 2U, 1U, kSlow),
    state(ParameterId::IdleActive, 3U, 6U, 0U, kSlow),
};
// 0x3FB: byte 0 ambient pressure; byte 2 bits 0-1 warm-up state (2 = over).
const CanSignalDefinition kAmbient[] = {
    {ParameterId::BarometricPressure, 0U, RawType::Unsigned8,
     ByteOrder::Little, 0.002f, 0.598f, 0.5f, 1.2f, kSlow},
    state(ParameterId::CoolantOverheat, 2U, 0U, 2U, kSlow),
};

#define DD_FRAME(id, signals) \
    {id, false, 8U, 0U, 0U, 0U, signals, sizeof(signals) / sizeof(signals[0])}

// 0x0F3: bytes 1-2 indicated engine speed (bits 12-23, x10 rpm); byte 3
// bits 4-5 shift advice (2 = upshift).
const CanSignalDefinition kRpmPetrol[] = {
    field(ParameterId::Rpm, 1U, 0xFFF0U, 4U, 10.0f, 0.0f, 0.0f, 8000.0f, kFast),
    state(ParameterId::UpshiftRequest, 3U, 4U, 2U, kFast),
};
const CanSignalDefinition kRpmDiesel[] = {
    field(ParameterId::Rpm, 1U, 0xFFF0U, 4U, 10.0f, 0.0f, 0.0f, 6000.0f, kFast),
    state(ParameterId::UpshiftRequest, 3U, 4U, 2U, kFast),
};

const CanFrameDefinition kPetrolFrames[] = {
    DD_FRAME(0x0D9U, kAccelerator), DD_FRAME(0x0F3U, kRpmPetrol),
    DD_FRAME(0x1A1U, kSpeed),       DD_FRAME(0x281U, kBattery),
    DD_FRAME(0x3F9U, kEngine),      DD_FRAME(0x3FBU, kAmbient),
};
const CanFrameDefinition kDieselFrames[] = {
    DD_FRAME(0x0D9U, kAccelerator), DD_FRAME(0x0F3U, kRpmDiesel),
    DD_FRAME(0x1A1U, kSpeed),       DD_FRAME(0x281U, kBattery),
    DD_FRAME(0x3F9U, kEngine),      DD_FRAME(0x3FBU, kAmbient),
};
// Some taps expose actual engine speed. Keep it separate from 0x0F3
// so indicated and actual RPM cannot overwrite each other.
const CanSignalDefinition kActualRpm[] = {
    {ParameterId::Rpm, 5U, RawType::Unsigned16, ByteOrder::Little,
     0.25f, 0.0f, 0.0f, 10000.0f, kFast},
};
const CanSignalDefinition kShiftOnly[] = {
    state(ParameterId::UpshiftRequest, 3U, 4U, 2U, kFast),
};
const CanFrameDefinition kActualFrames[] = {
    DD_FRAME(0x0A5U, kActualRpm), DD_FRAME(0x0D9U, kAccelerator),
    DD_FRAME(0x0F3U, kShiftOnly), DD_FRAME(0x1A1U, kSpeed),
    DD_FRAME(0x281U, kBattery), DD_FRAME(0x3F9U, kEngine),
    DD_FRAME(0x3FBU, kAmbient),
};
#undef DD_FRAME

constexpr const char* kSource = "https://github.com/handmade0octopus/gauge.s-sorek.uk/blob/8b4dd1682fc6373f30874cedd91eb60955afa0e3/definitions/1-Chassis/F-series-BN2020.json";
constexpr const char* kRevision = "Gauge.S 8b4dd16; f-tap 90aa487";
}  // namespace

const CanProfile kBmwFEngineProfile{
    "bmw_f_engine_can", "BMW F BN2020 RPM A5", "BMW F-series",
    "PT-CAN engine RPM", CanProfileVerification::Experimental,
    500000U, kSource, kRevision,
    "Actual RPM from 0x0A5 only. Use F30 Petrol/Diesel for indicated RPM from 0x0F3.",
    kActualFrames, sizeof(kActualFrames) / sizeof(kActualFrames[0])};

const CanProfile kBmwF30PetrolProfile{
    "bmw_f30_petrol_experimental", "BMW F30 Petrol", "BMW F-series DME",
    "F-series PT-CAN broadcast", CanProfileVerification::Experimental,
    500000U, kSource, kRevision,
    "Community PT-CAN map, unverified on F30; tap PT-CAN behind gateway, not OBD",
    kPetrolFrames, sizeof(kPetrolFrames) / sizeof(kPetrolFrames[0])};

const CanProfile kBmwF30DieselProfile{
    "bmw_f30_diesel_experimental", "BMW F30 Diesel", "BMW F-series DDE",
    "F-series PT-CAN broadcast", CanProfileVerification::Experimental,
    500000U, kSource, kRevision,
    "Community PT-CAN map, unverified on F30; same frames as petrol; tap PT-CAN behind gateway, not OBD",
    kDieselFrames, sizeof(kDieselFrames) / sizeof(kDieselFrames[0])};
