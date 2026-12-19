#include "ecu/profiles/profile_declarations.h"

// BMW F-series engine data read through the OBD socket with UDS polling
// (dynamic DID, ISO-TP with BMW extended addressing: tester 0x6F1 -> 0x12,
// answers on 0x612). DIDs, lengths and scaling come from the Gauge.S
// definitions (MIT, sorek.uk) captured on live cars; DID data is read
// big-endian. Not verified in a car by this project.
namespace {
constexpr uint32_t kTimeout = 1000U;

constexpr CanSignalDefinition u16(ParameterId parameter, uint8_t offset,
                                  float scale, float bias, float minimum,
                                  float maximum) {
    return {parameter, offset, RawType::Unsigned16, ByteOrder::Big, scale,
            bias, minimum, maximum, kTimeout};
}
constexpr CanSignalDefinition s16(ParameterId parameter, uint8_t offset,
                                  float scale, float bias, float minimum,
                                  float maximum) {
    return {parameter, offset, RawType::Signed16, ByteOrder::Big, scale,
            bias, minimum, maximum, kTimeout};
}
constexpr CanSignalDefinition u8(ParameterId parameter, uint8_t offset,
                                 float scale, float bias, float minimum,
                                 float maximum) {
    return {parameter, offset, RawType::Unsigned8, ByteOrder::Big, scale,
            bias, minimum, maximum, kTimeout};
}
constexpr float kKgPerHourToGramsPerSecond = 1.0f / 3.6f;

// EDC17 DDE7.01/7.41 (N47, N57, B47 diesel), dynamic DID 0xF303.
const UdsRecord kDde7Records[] = {
    {0x5955U, 2U}, {0x4841U, 2U}, {0x42C8U, 2U}, {0x4CF0U, 2U},
    {0x4846U, 2U}, {0x44EFU, 2U}, {0x4746U, 2U}, {0x4232U, 2U},
    {0x47DFU, 2U}, {0x4C14U, 2U}, {0x5205U, 1U},
};
const CanSignalDefinition kDde7Signals[] = {
    u16(ParameterId::Rpm, 0U, 0.5f, 0.0f, 0.0f, 6000.0f),
    u16(ParameterId::Map, 2U, 0.00015259f, 0.0f, 0.0f, 5.0f),
    u16(ParameterId::BoostTarget, 4U, 9.1554e-05f, 0.0f, 0.0f, 5.0f),
    u16(ParameterId::BarometricPressure, 6U, 3.0518e-05f, 0.0f, 0.5f, 1.2f),
    u16(ParameterId::Iat, 8U, 0.1f, -273.14f, -40.0f, 150.0f),
    u16(ParameterId::Egt1, 10U, 0.031281f, -50.0f, -50.0f, 1200.0f),
    u16(ParameterId::FuelPressure, 12U, 0.076295f, 0.0f, 0.0f, 3000.0f),
    u16(ParameterId::AcceleratorPosition, 14U, 0.001526f, 0.0f, 0.0f, 100.0f),
    u16(ParameterId::MassAirFlow, 16U, 0.1f * kKgPerHourToGramsPerSecond, 0.0f, 0.0f, 500.0f),
    u16(ParameterId::Speed, 18U, 0.004578f, 0.0f, 0.0f, 300.0f),
    u8(ParameterId::Clt, 20U, 1.0f, -40.0f, -40.0f, 150.0f),
};
const UdsPollSpec kDde7Poll{
    0x6F1U, 0x612U, 0x12U, 0xF1U, 0xF303U,
    kDde7Records, sizeof(kDde7Records) / sizeof(kDde7Records[0]),
    kDde7Signals, sizeof(kDde7Signals) / sizeof(kDde7Signals[0]), 20U};

// MEVD17.2 (N55 petrol), dynamic DID 0xF300. No coolant DID in the source.
const UdsRecord kN55Records[] = {
    {0x4807U, 2U}, {0x581EU, 1U}, {0x4A2DU, 2U}, {0x582CU, 2U},
    {0x4201U, 2U}, {0x4AB0U, 2U}, {0x582FU, 1U}, {0x58EFU, 2U},
    {0x480BU, 2U}, {0x5881U, 1U}, {0x4A49U, 2U}, {0x5818U, 1U},
    {0x4AB1U, 2U}, {0x4600U, 2U},
};
const CanSignalDefinition kN55Signals[] = {
    u16(ParameterId::Rpm, 0U, 0.25f, 0.0f, 0.0f, 8000.0f),
    u8(ParameterId::Iat, 2U, 0.75f, -48.0f, -40.0f, 150.0f),
    u16(ParameterId::Map, 3U, 7.8125e-05f, 0.0f, 0.0f, 5.0f),
    u16(ParameterId::Lambda, 5U, 0.000244140625f, 0.0f, 0.5f, 2.0f),
    u16(ParameterId::BarometricPressure, 7U, 3.90625e-05f, 0.0f, 0.5f, 1.2f),
    u16(ParameterId::BoostTarget, 9U, 3.90625e-05f, 0.0f, 0.0f, 5.0f),
    u8(ParameterId::Egt1, 11U, 5.0f, -50.0f, -50.0f, 1200.0f),
    u16(ParameterId::FuelPressure, 12U, 0.005f, 0.0f, 0.0f, 300.0f),
    u16(ParameterId::AcceleratorPosition, 14U, 0.00152588f, 0.0f, 0.0f, 100.0f),
    u8(ParameterId::Gear, 16U, 1.0f, 0.0f, 0.0f, 8.0f),
    s16(ParameterId::IgnitionTiming, 17U, 0.1f, 0.0f, -40.0f, 70.0f),
    u8(ParameterId::MassAirFlow, 19U, 4.0f * kKgPerHourToGramsPerSecond, 0.0f, 0.0f, 500.0f),
    s16(ParameterId::Speed, 20U, 0.01f, 0.0f, 0.0f, 350.0f),
    s16(ParameterId::Tps, 22U, 0.0078125f, 0.0f, 0.0f, 100.0f),
};
const UdsPollSpec kN55Poll{
    0x6F1U, 0x612U, 0x12U, 0xF1U, 0xF300U,
    kN55Records, sizeof(kN55Records) / sizeof(kN55Records[0]),
    kN55Signals, sizeof(kN55Signals) / sizeof(kN55Signals[0]), 20U};

constexpr const char* kRevision = "Gauge.S 8b4dd16";
}  // namespace

const CanProfile kBmwDde7ObdProfile{
    "bmw_dde7_obd_experimental", "BMW Diesel OBD DDE7", "BMW EDC17 DDE7",
    "UDS dynamic DID 0xF303 over OBD", CanProfileVerification::Experimental,
    500000U,
    "https://github.com/handmade0octopus/gauge.s-sorek.uk/blob/8b4dd1682fc6373f30874cedd91eb60955afa0e3/definitions/2-CAN-2007-up/EDC17-DDE7.json",
    kRevision,
    "Polls the DDE through the OBD socket (transmits); N47/N57/B47 F-series; unverified here",
    nullptr, 0U, &kDde7Poll};

const CanProfile kBmwN55ObdProfile{
    "bmw_n55_obd_experimental", "BMW N55 OBD MEVD17", "BMW MEVD17.2",
    "UDS dynamic DID 0xF300 over OBD", CanProfileVerification::Experimental,
    500000U,
    "https://github.com/handmade0octopus/gauge.s-sorek.uk/blob/8b4dd1682fc6373f30874cedd91eb60955afa0e3/definitions/2-CAN-2007-up/mevd17.2-X35i-M2.json",
    kRevision,
    "Polls the DME through the OBD socket (transmits); N55 F-series; no coolant DID; unverified here",
    nullptr, 0U, &kN55Poll};
