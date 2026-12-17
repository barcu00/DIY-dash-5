#include "ecu/profiles/profile_declarations.h"

// Gauge.S 8b4dd16. See docs/bmw-can.md for assumptions and exclusions.
namespace {
const CanSignalDefinition E460x316[] = {
    {ParameterId::Rpm, 2U, RawType::Unsigned16, ByteOrder::Little,
     0.15625f, 0.0f, 0.0f, 10500.0f, 1000U},
};
const CanSignalDefinition E460x329[] = {
    {ParameterId::Clt, 1U, RawType::Unsigned8, ByteOrder::Little,
     0.75f, -48.0f, -48.0f, 160.0f, 1000U},
    {ParameterId::Tps, 5U, RawType::Unsigned8, ByteOrder::Little,
     0.390625f, 0.0f, 0.0f, 100.0f, 1000U},
    {ParameterId::ClutchPressed, 3U, RawType::Unsigned8, ByteOrder::Little,
     1.0f, 0.0f, 0.0f, 1.0f, 1000U, CanSignalKind::MaskedFlag, 1U, 0U, 1ULL},
    {ParameterId::BarometricPressure, 2U, RawType::Unsigned8, ByteOrder::Little,
     0.002f, 0.598f, 0.5f, 1.3f, 1000U},
    {ParameterId::BrakePressed, 6U, RawType::Unsigned8, ByteOrder::Little,
     1.0f, 0.0f, 0.0f, 1.0f, 1000U, CanSignalKind::MaskedFlag, 1U, 0U, 2ULL},
    {ParameterId::BrakeSystemFault, 6U, RawType::Unsigned8, ByteOrder::Little,
     1.0f, 0.0f, 0.0f, 1.0f, 1000U, CanSignalKind::MaskedFlag, 2U, 1U, 2ULL},
    {ParameterId::KickdownActive, 6U, RawType::Unsigned8, ByteOrder::Little,
     1.0f, 0.0f, 0.0f, 1.0f, 1000U, CanSignalKind::MaskedFlag, 4U, 2U, 2ULL},
    {ParameterId::EngineRunning, 3U, RawType::Unsigned8, ByteOrder::Little,
     1.0f, 0.0f, 0.0f, 1.0f, 1000U, CanSignalKind::MaskedFlag, 16U, 4U, 2ULL},
};
const CanSignalDefinition E460x545[] = {
    {ParameterId::OilTemperature, 4U, RawType::Unsigned8, ByteOrder::Little,
     1.0f, -48.0f, -48.0f, 190.0f, 1000U},
    {ParameterId::CheckEngine, 0U, RawType::Unsigned8, ByteOrder::Little,
     1.0f, 0.0f, 0.0f, 1.0f, 1000U, CanSignalKind::MaskedFlag, 2U, 1U, 2ULL},
    {ParameterId::CoolantOverheat, 3U, RawType::Unsigned8, ByteOrder::Little,
     1.0f, 0.0f, 0.0f, 1.0f, 1000U, CanSignalKind::MaskedFlag, 8U, 3U, 2ULL},
};
const CanFrameDefinition E46Frames[] = {
    {0x316U, false, 8U, 0U, 0U, 0U, E460x316, sizeof(E460x316) / sizeof(E460x316[0])},
    {0x329U, false, 8U, 0U, 0U, 0U, E460x329, sizeof(E460x329) / sizeof(E460x329[0])},
    {0x545U, false, 8U, 0U, 0U, 0U, E460x545, sizeof(E460x545) / sizeof(E460x545[0])},
};

const CanSignalDefinition E900x0AA[] = {
    {ParameterId::AcceleratorPosition, 3U, RawType::Unsigned8, ByteOrder::Little,
     0.39063f, 0.0f, 0.0f, 100.0f, 1000U},
    {ParameterId::Rpm, 4U, RawType::Unsigned16, ByteOrder::Little,
     0.25f, 0.0f, 0.0f, 10500.0f, 1000U},
};
const CanSignalDefinition E900x1D0[] = {
    {ParameterId::Clt, 0U, RawType::Unsigned8, ByteOrder::Little,
     1.0f, -48.0f, -48.0f, 160.0f, 1000U},
    {ParameterId::OilTemperature, 1U, RawType::Unsigned8, ByteOrder::Little,
     1.0f, -48.0f, -48.0f, 190.0f, 1000U},
    {ParameterId::BarometricPressure, 3U, RawType::Unsigned8, ByteOrder::Little,
     0.002f, 0.598f, 0.5f, 1.3f, 1000U},
    {ParameterId::EngineRunning, 2U, RawType::Unsigned8, ByteOrder::Little,
     1.0f, 0.0f, 0.0f, 1.0f, 1000U, CanSignalKind::MaskedFlag, 48U, 4U, 4ULL},
};
const CanSignalDefinition E900x1A0[] = {
    {ParameterId::Speed, 0U, RawType::Unsigned16, ByteOrder::Little,
     0.1f, 0.0f, 0.0f, 400.0f, 1000U, CanSignalKind::Linear, 0xfffU},
};
const CanSignalDefinition E900x0CE[] = {
    {ParameterId::WheelSpeedLf, 0U, RawType::Signed16, ByteOrder::Little,
     0.0625f, 0.0f, -400.0f, 400.0f, 1000U},
    {ParameterId::WheelSpeedRf, 2U, RawType::Signed16, ByteOrder::Little,
     0.0625f, 0.0f, -400.0f, 400.0f, 1000U},
    {ParameterId::WheelSpeedLr, 4U, RawType::Signed16, ByteOrder::Little,
     0.0625f, 0.0f, -400.0f, 400.0f, 1000U},
    {ParameterId::WheelSpeedRr, 6U, RawType::Signed16, ByteOrder::Little,
     0.0625f, 0.0f, -400.0f, 400.0f, 1000U},
};
const CanFrameDefinition E90Frames[] = {
    {0x0AAU, false, 8U, 0U, 0U, 0U, E900x0AA, sizeof(E900x0AA) / sizeof(E900x0AA[0])},
    {0x1D0U, false, 8U, 0U, 0U, 0U, E900x1D0, sizeof(E900x1D0) / sizeof(E900x1D0[0])},
    {0x1A0U, false, 8U, 0U, 0U, 0U, E900x1A0, sizeof(E900x1A0) / sizeof(E900x1A0[0])},
    {0x0CEU, false, 8U, 0U, 0U, 0U, E900x0CE, sizeof(E900x0CE) / sizeof(E900x0CE[0])},
};

const CanSignalDefinition Dde6Data[] = {
    {ParameterId::AcceleratorPosition, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.003052f, 0.0f, 0.0f, 100.0f, 2000U},
    {ParameterId::BoostTarget, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.000125002f, 0.0f, 0.0f, 6.0f, 2000U},
    {ParameterId::Map, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.000125002f, 0.0f, 0.0f, 6.0f, 2000U},
    {ParameterId::Egt1, 0U, RawType::Unsigned16, ByteOrder::Big,
     1.000244f, -51.085797f, -50.0f, 1300.0f, 2000U},
    {ParameterId::FuelTemperature, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.016787f, -50.13844f, -50.0f, 160.0f, 2000U},
    {ParameterId::Lambda, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.00061f, 0.0f, 0.0f, 5.0f, 2000U},
    {ParameterId::MassAirFlow, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.01356361111111111f, -444.4365233333333f, 0.0f, 1200.0f, 2000U},
    {ParameterId::Rpm, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.125002f, 0.0f, 0.0f, 10500.0f, 2000U},
    {ParameterId::FuelPressure, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.030518f, 0.0f, 0.0f, 3200.0f, 2000U},
};
const UdsRecord Dde6Records[] = {
    {0x0086U, 2U},  // Accelerator Pedal
    {0x00C6U, 2U},  // Target MAP
    {0x0091U, 2U},  // MAP
    {0x00C2U, 2U},  // EGT
    {0x00A0U, 2U},  // Fuel Temp
    {0x181AU, 2U},  // Lambda 1
    {0x0080U, 2U},  // Mass Airflow
    {0x009EU, 2U},  // Engine Speed
    {0x00DFU, 2U},  // Fuel Pressure
};
const UdsPollSpec Dde6Poll{
    0x6F1U, 0x612U, 0x12U, 0xF1U, 0U,
    Dde6Records, sizeof(Dde6Records) / sizeof(Dde6Records[0]),
    Dde6Data, sizeof(Dde6Data) / sizeof(Dde6Data[0]), 50U, true};

const CanSignalDefinition Dde73Data[] = {
    {ParameterId::Rpm, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.5f, 0.0f, 0.0f, 10500.0f, 2000U},
    {ParameterId::MassAirFlow, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.02777777777777778f, 0.0f, 0.0f, 1200.0f, 2000U},
    {ParameterId::Speed, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.004578f, 0.0f, 0.0f, 400.0f, 2000U},
    {ParameterId::AcceleratorPosition, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.012207f, 0.0f, 0.0f, 100.0f, 2000U},
    {ParameterId::Clt, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.01f, -100.0f, -48.0f, 160.0f, 2000U},
    {ParameterId::OilTemperature, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.01f, -100.0f, -48.0f, 190.0f, 2000U},
    {ParameterId::Iat, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.1f, -273.14f, -50.0f, 180.0f, 2000U},
    {ParameterId::Map, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.000091554f, 0.0f, 0.0f, 6.0f, 2000U},
    {ParameterId::BoostTarget, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.000091554f, 0.0f, 0.0f, 6.0f, 2000U},
    {ParameterId::FuelPressure, 0U, RawType::Unsigned8, ByteOrder::Big,
     7.843137f, 0.0f, 0.0f, 3200.0f, 2000U},
    {ParameterId::Egt1, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.031281f, -50.0f, -50.0f, 1300.0f, 2000U},
    {ParameterId::BatteryVoltage, 0U, RawType::Unsigned8, ByteOrder::Big,
     0.1f, 0.0f, 0.0f, 20.0f, 2000U},
};
const UdsRecord Dde73Records[] = {
    {0x1881U, 2U},  // Engine Speed
    {0x0708U, 2U},  // Mass Airflow
    {0x0B40U, 2U},  // Vehicle Speed
    {0x0162U, 2U},  // Accelerator Pedal
    {0x0547U, 2U},  // Coolant Temp
    {0x0458U, 2U},  // Oil Temp
    {0x0772U, 2U},  // Intake Air Temp
    {0x076DU, 2U},  // MAP
    {0x01F4U, 2U},  // Target MAP
    {0x0676U, 1U},  // Fuel Pressure
    {0x041BU, 2U},  // EGT Pre-DPF
    {0x012EU, 1U},  // Battery Voltage
};
const UdsPollSpec Dde73Poll{
    0x6F1U, 0x612U, 0x12U, 0xF1U, 0U,
    Dde73Records, sizeof(Dde73Records) / sizeof(Dde73Records[0]),
    Dde73Data, sizeof(Dde73Data) / sizeof(Dde73Data[0]), 50U, true};

const CanSignalDefinition B58Data[] = {
    {ParameterId::Rpm, 0U, RawType::Signed16, ByteOrder::Big,
     0.5f, 0.0f, 0.0f, 10500.0f, 2000U},
    {ParameterId::Iat, 2U, RawType::Unsigned8, ByteOrder::Big,
     0.75f, -48.0f, -50.0f, 180.0f, 2000U},
    {ParameterId::Map, 3U, RawType::Unsigned16, ByteOrder::Big,
     0.000078125f, 0.0f, 0.0f, 6.0f, 2000U},
    {ParameterId::Lambda, 5U, RawType::Unsigned16, ByteOrder::Big,
     0.000244140625f, 0.0f, 0.0f, 5.0f, 2000U},
    {ParameterId::BarometricPressure, 7U, RawType::Unsigned16, ByteOrder::Big,
     0.0000390625f, 0.0f, 0.5f, 1.3f, 2000U},
    {ParameterId::BoostTarget, 9U, RawType::Unsigned16, ByteOrder::Big,
     0.0000390625f, 0.0f, 0.0f, 6.0f, 2000U},
    {ParameterId::Egt1, 11U, RawType::Signed16, ByteOrder::Big,
     0.1f, -273.14f, -50.0f, 1300.0f, 2000U},
    {ParameterId::FuelPressure, 13U, RawType::Unsigned16, ByteOrder::Big,
     0.02f, 0.0f, 0.0f, 3200.0f, 2000U},
    {ParameterId::AcceleratorPosition, 15U, RawType::Signed16, ByteOrder::Big,
     0.01220703f, 0.0f, 0.0f, 100.0f, 2000U},
    {ParameterId::Gear, 17U, RawType::Unsigned8, ByteOrder::Big,
     1.0f, 0.0f, 0.0f, 10.0f, 2000U},
    {ParameterId::IgnitionTiming, 18U, RawType::Signed16, ByteOrder::Big,
     0.1f, 0.0f, -65.0f, 90.0f, 2000U},
    {ParameterId::MassAirFlow, 20U, RawType::Unsigned8, ByteOrder::Big,
     1.1111111111111112f, 0.0f, 0.0f, 1200.0f, 2000U},
    {ParameterId::Speed, 21U, RawType::Signed16, ByteOrder::Big,
     0.01f, 0.0f, 0.0f, 400.0f, 2000U},
    {ParameterId::Tps, 23U, RawType::Signed16, ByteOrder::Big,
     0.0078125f, 0.0f, 0.0f, 100.0f, 2000U},
    {ParameterId::Clt, 25U, RawType::Unsigned8, ByteOrder::Big,
     0.75f, -48.0f, -48.0f, 160.0f, 2000U},
    {ParameterId::OilTemperature, 26U, RawType::Unsigned16, ByteOrder::Big,
     0.75f, -48.0f, -48.0f, 190.0f, 2000U},
};
const UdsRecord B58Records[] = {
    {0x4807U, 2U},  // Engine Speed
    {0x581EU, 1U},  // Intake Air Temp
    {0x4A2DU, 2U},  // MAP
    {0x582CU, 2U},  // Lambda 1
    {0x4201U, 2U},  // Ambient Pressure
    {0x4AB0U, 2U},  // Target MAP
    {0x582FU, 2U},  // EGT
    {0x5658U, 2U},  // Fuel Pressure
    {0x480BU, 2U},  // Accelerator Pedal
    {0x5881U, 1U},  // Gear
    {0x4A49U, 2U},  // Ignition Cyl 1
    {0x5818U, 1U},  // Mass Airflow
    {0x4AB1U, 2U},  // Vehicle Speed
    {0x4600U, 2U},  // Throttle Position
    {0x4300U, 1U},  // Coolant Temp
    {0x4402U, 2U},  // Oil Temp
};
const UdsPollSpec B58Poll{
    0x6F1U, 0x612U, 0x12U, 0xF1U, 0xF300U,
    B58Records, sizeof(B58Records) / sizeof(B58Records[0]),
    B58Data, sizeof(B58Data) / sizeof(B58Data[0]), 20U, false};

const CanSignalDefinition Msd80Data[] = {
    {ParameterId::Rpm, 0U, RawType::Unsigned16, ByteOrder::Big,
     1.0f, 0.0f, 0.0f, 10500.0f, 2000U},
    {ParameterId::MassAirFlow, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.008680555555555556f, 0.0f, 0.0f, 1200.0f, 2000U},
    {ParameterId::Tps, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.00729414634406567f, 0.0f, 0.0f, 100.0f, 2000U},
    {ParameterId::AcceleratorPosition, 0U, RawType::Unsigned8, ByteOrder::Big,
     0.390625f, 0.0f, 0.0f, 100.0f, 2000U},
    {ParameterId::Map, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.0000390625f, 0.0f, 0.0f, 6.0f, 2000U},
    {ParameterId::BoostTarget, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.0000390625f, 0.0f, 0.0f, 6.0f, 2000U},
    {ParameterId::FuelPressure, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.00530672168731689f, 0.0f, 0.0f, 3200.0f, 2000U},
    {ParameterId::IgnitionTiming, 0U, RawType::Unsigned8, ByteOrder::Big,
     0.5f, -64.0f, -65.0f, 90.0f, 2000U},
    {ParameterId::Lambda, 0U, RawType::Unsigned8, ByteOrder::Big,
     0.0078125f, 0.0f, 0.0f, 5.0f, 2000U},
    {ParameterId::Lambda2, 0U, RawType::Unsigned8, ByteOrder::Big,
     0.0078125f, 0.0f, 0.0f, 5.0f, 2000U},
    {ParameterId::Iat, 0U, RawType::Unsigned8, ByteOrder::Big,
     0.390625f, 0.0f, -50.0f, 180.0f, 2000U},
    {ParameterId::Clt, 0U, RawType::Unsigned8, ByteOrder::Big,
     0.75f, -47.0f, -48.0f, 160.0f, 2000U},
    {ParameterId::OilTemperature, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.1f, 0.0f, -48.0f, 190.0f, 2000U},
    {ParameterId::Gear, 0U, RawType::Unsigned8, ByteOrder::Big,
     1.0f, 0.0f, 0.0f, 10.0f, 2000U},
};
const UdsRecord Msd80Records[] = {
    {0x4807U, 2U},  // Engine Speed
    {0x4203U, 2U},  // Mass Airflow
    {0x4600U, 2U},  // Throttle Position
    {0x480BU, 1U},  // Accelerator Pedal
    {0x5A2DU, 2U},  // MAP
    {0x5AB0U, 2U},  // Target MAP
    {0x5A2FU, 2U},  // Fuel Pressure
    {0x580EU, 1U},  // Ignition Cyl 1
    {0x5889U, 1U},  // Lambda 1
    {0x588AU, 1U},  // Lambda 2
    {0x581EU, 1U},  // Intake Air Temp
    {0x4300U, 1U},  // Coolant Temp
    {0x4402U, 2U},  // Oil Temp
    {0x5881U, 1U},  // Gear
};
const UdsPollSpec Msd80Poll{
    0x6F1U, 0x612U, 0x12U, 0xF1U, 0U,
    Msd80Records, sizeof(Msd80Records) / sizeof(Msd80Records[0]),
    Msd80Data, sizeof(Msd80Data) / sizeof(Msd80Data[0]), 50U, true};

const CanSignalDefinition Mss60Data[] = {
    {ParameterId::Rpm, 0U, RawType::Unsigned16, ByteOrder::Big,
     1.0f, 0.0f, 0.0f, 10500.0f, 2000U},
    {ParameterId::AcceleratorPosition, 0U, RawType::Signed16, ByteOrder::Big,
     0.1f, 0.0f, 0.0f, 100.0f, 2000U},
    {ParameterId::Lambda, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.00006103515625f, 0.0f, 0.0f, 5.0f, 2000U},
    {ParameterId::Lambda2, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.00006103515625f, 0.0f, 0.0f, 5.0f, 2000U},
    {ParameterId::Clt, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.1f, -273.2f, -48.0f, 160.0f, 2000U},
    {ParameterId::OilTemperature, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.1f, -273.2f, -48.0f, 190.0f, 2000U},
    {ParameterId::Gear, 0U, RawType::Unsigned16, ByteOrder::Big,
     1.0f, 0.0f, 0.0f, 10.0f, 2000U},
    {ParameterId::Speed, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.0625f, 0.0f, 0.0f, 400.0f, 2000U},
};
const UdsRecord Mss60Records[] = {
    {0x5800U, 2U},  // Engine Speed
    {0x5818U, 2U},  // Accelerator Pedal
    {0x5827U, 2U},  // Lambda 1
    {0x5828U, 2U},  // Lambda 2
    {0x5802U, 2U},  // Coolant Temp
    {0x581CU, 2U},  // Oil Temp
    {0x581BU, 2U},  // Gear
    {0x581AU, 2U},  // Vehicle Speed
};
const UdsPollSpec Mss60Poll{
    0x6F1U, 0x612U, 0x12U, 0xF1U, 0U,
    Mss60Records, sizeof(Mss60Records) / sizeof(Mss60Records[0]),
    Mss60Data, sizeof(Mss60Data) / sizeof(Mss60Data[0]), 50U, true};

const CanSignalDefinition Msv70Data[] = {
    {ParameterId::Rpm, 0U, RawType::Unsigned16, ByteOrder::Big,
     1.0f, 0.0f, 0.0f, 10500.0f, 2000U},
    {ParameterId::AcceleratorPosition, 0U, RawType::Unsigned8, ByteOrder::Big,
     0.390625f, 0.0f, 0.0f, 100.0f, 2000U},
    {ParameterId::Clt, 0U, RawType::Unsigned8, ByteOrder::Big,
     0.75f, -48.0f, -48.0f, 160.0f, 2000U},
    {ParameterId::OilTemperature, 0U, RawType::Signed16, ByteOrder::Big,
     0.1f, 0.0f, -48.0f, 190.0f, 2000U},
    {ParameterId::IgnitionTiming, 0U, RawType::Unsigned8, ByteOrder::Big,
     0.5f, -64.0f, -65.0f, 90.0f, 2000U},
    {ParameterId::Lambda, 0U, RawType::Unsigned8, ByteOrder::Big,
     0.0078125f, 0.0f, 0.0f, 5.0f, 2000U},
    {ParameterId::Lambda2, 0U, RawType::Unsigned8, ByteOrder::Big,
     0.0078125f, 0.0f, 0.0f, 5.0f, 2000U},
    {ParameterId::Iat, 0U, RawType::Unsigned8, ByteOrder::Big,
     0.75f, -48.0f, -50.0f, 180.0f, 2000U},
    {ParameterId::BarometricPressure, 0U, RawType::Unsigned8, ByteOrder::Big,
     0.01f, 0.0f, 0.5f, 1.3f, 2000U},
    {ParameterId::BatteryVoltage, 0U, RawType::Unsigned8, ByteOrder::Big,
     0.256f, 0.0f, 0.0f, 20.0f, 2000U},
    {ParameterId::Gear, 0U, RawType::Unsigned8, ByteOrder::Big,
     1.0f, 0.0f, 0.0f, 10.0f, 2000U},
};
const UdsRecord Msv70Records[] = {
    {0x4807U, 2U},  // Engine Speed
    {0x5814U, 1U},  // Accelerator Pedal
    {0x4300U, 1U},  // Coolant Temp
    {0x4402U, 2U},  // Oil Temp
    {0x580EU, 1U},  // Ignition Cyl 1
    {0x5889U, 1U},  // Lambda 1
    {0x588AU, 1U},  // Lambda 2
    {0x581EU, 1U},  // Intake Air Temp
    {0x5801U, 1U},  // Ambient Pressure
    {0x5815U, 1U},  // Battery Voltage
    {0x5881U, 1U},  // Gear
};
const UdsPollSpec Msv70Poll{
    0x6F1U, 0x612U, 0x12U, 0xF1U, 0U,
    Msv70Records, sizeof(Msv70Records) / sizeof(Msv70Records[0]),
    Msv70Data, sizeof(Msv70Data) / sizeof(Msv70Data[0]), 50U, true};

const CanSignalDefinition Msv80Data[] = {
    {ParameterId::Rpm, 0U, RawType::Unsigned16, ByteOrder::Big,
     1.0f, 0.0f, 0.0f, 10500.0f, 2000U},
    {ParameterId::MassAirFlow, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.008680555555555556f, 0.0f, 0.0f, 1200.0f, 2000U},
    {ParameterId::Tps, 0U, RawType::Unsigned16, ByteOrder::Big,
     0.00729414634406567f, 0.0f, 0.0f, 100.0f, 2000U},
    {ParameterId::AcceleratorPosition, 0U, RawType::Unsigned8, ByteOrder::Big,
     0.390625f, 0.0f, 0.0f, 100.0f, 2000U},
    {ParameterId::IgnitionTiming, 0U, RawType::Unsigned8, ByteOrder::Big,
     0.5f, -64.0f, -65.0f, 90.0f, 2000U},
    {ParameterId::Lambda, 0U, RawType::Unsigned8, ByteOrder::Big,
     0.0078125f, 0.0f, 0.0f, 5.0f, 2000U},
    {ParameterId::Lambda2, 0U, RawType::Unsigned8, ByteOrder::Big,
     0.0078125f, 0.0f, 0.0f, 5.0f, 2000U},
    {ParameterId::Iat, 0U, RawType::Unsigned8, ByteOrder::Big,
     0.75f, -48.0f, -50.0f, 180.0f, 2000U},
    {ParameterId::Clt, 0U, RawType::Unsigned8, ByteOrder::Big,
     0.75f, -48.0f, -48.0f, 160.0f, 2000U},
    {ParameterId::OilTemperature, 0U, RawType::Signed16, ByteOrder::Big,
     0.1f, 0.0f, -48.0f, 190.0f, 2000U},
    {ParameterId::Gear, 0U, RawType::Unsigned8, ByteOrder::Big,
     1.0f, 0.0f, 0.0f, 10.0f, 2000U},
    {ParameterId::Speed, 0U, RawType::Unsigned8, ByteOrder::Big,
     1.0f, 0.0f, 0.0f, 400.0f, 2000U},
};
const UdsRecord Msv80Records[] = {
    {0x4807U, 2U},  // Engine Speed
    {0x4203U, 2U},  // Mass Airflow
    {0x4600U, 2U},  // Throttle Position
    {0x480BU, 1U},  // Accelerator Pedal
    {0x580EU, 1U},  // Ignition Cyl 1
    {0x5889U, 1U},  // Lambda 1
    {0x588AU, 1U},  // Lambda 2
    {0x581EU, 1U},  // Intake Air Temp
    {0x4300U, 1U},  // Coolant Temp
    {0x4402U, 2U},  // Oil Temp
    {0x5881U, 1U},  // Gear
    {0x580DU, 1U},  // Vehicle Speed
};
const UdsPollSpec Msv80Poll{
    0x6F1U, 0x612U, 0x12U, 0xF1U, 0U,
    Msv80Records, sizeof(Msv80Records) / sizeof(Msv80Records[0]),
    Msv80Data, sizeof(Msv80Data) / sizeof(Msv80Data[0]), 50U, true};

}  // namespace

const CanProfile kBmwE46Profile{
    "bmw_e46_can", "BMW E46 / E39 CAN11h", "BMW E46 / E39 CAN11h",
    "PT-CAN broadcast", CanProfileVerification::Experimental, 500000U,
    "https://github.com/handmade0octopus/gauge.s-sorek.uk/blob/8b4dd1682fc6373f30874cedd91eb60955afa0e3/definitions/1-Chassis/E46-E39-CAN11h.json",
    "Gauge.S 8b4dd16", "Receive only. Confirm bus and DLC on vehicle.",
    E46Frames, sizeof(E46Frames) / sizeof(E46Frames[0])};

const CanProfile kBmwE90Profile{
    "bmw_e90_can", "BMW E9x / E8x BN2000", "BMW E9x / E8x BN2000",
    "PT-CAN broadcast", CanProfileVerification::Experimental, 500000U,
    "https://github.com/handmade0octopus/gauge.s-sorek.uk/blob/8b4dd1682fc6373f30874cedd91eb60955afa0e3/definitions/1-Chassis/E9X-E8X-bn2000.json",
    "Gauge.S 8b4dd16", "Receive only. Confirm bus and DLC on vehicle.",
    E90Frames, sizeof(E90Frames) / sizeof(E90Frames[0])};

const CanProfile kBmwDde6Profile{
    "bmw_dde6_obd", "BMW DDE6 M57 OBD", "BMW DDE6 M57",
    "D-CAN individual 0x22 (trial)", CanProfileVerification::Experimental, 500000U,
    "https://github.com/handmade0octopus/gauge.s-sorek.uk/blob/8b4dd1682fc6373f30874cedd91eb60955afa0e3/definitions/2-CAN-2007-up/DDE6-D62M57A0-can.json",
    "Gauge.S 8b4dd16", "Transmits diagnostic requests. ECU support and scaling unverified.",
    nullptr, 0U, &Dde6Poll};

const CanProfile kBmwDde73Profile{
    "bmw_dde73_obd", "BMW DDE7.3 N57 E90 OBD", "BMW DDE7.3 N57 E90",
    "D-CAN individual 0x22 (trial)", CanProfileVerification::Experimental, 500000U,
    "https://github.com/handmade0octopus/gauge.s-sorek.uk/blob/8b4dd1682fc6373f30874cedd91eb60955afa0e3/definitions/2-CAN-2007-up/DDE73-N57-E90.json",
    "Gauge.S 8b4dd16", "Transmits diagnostic requests. ECU support and scaling unverified.",
    nullptr, 0U, &Dde73Poll};

const CanProfile kBmwB58Profile{
    "bmw_b58_obd", "BMW MG1 B58 OBD", "BMW MG1 B58",
    "UDS dynamic DID 0xF300", CanProfileVerification::Experimental, 500000U,
    "https://github.com/handmade0octopus/gauge.s-sorek.uk/blob/8b4dd1682fc6373f30874cedd91eb60955afa0e3/definitions/2-CAN-2007-up/MG1-B58.json",
    "Gauge.S 8b4dd16", "Transmits diagnostic requests. ECU support and scaling unverified.",
    nullptr, 0U, &B58Poll};

const CanProfile kBmwMsd80Profile{
    "bmw_msd80_obd", "BMW MSD80 OBD", "BMW MSD80",
    "D-CAN individual 0x22 (trial)", CanProfileVerification::Experimental, 500000U,
    "https://github.com/handmade0octopus/gauge.s-sorek.uk/blob/8b4dd1682fc6373f30874cedd91eb60955afa0e3/definitions/2-CAN-2007-up/MSD80.json",
    "Gauge.S 8b4dd16", "Transmits diagnostic requests. ECU support and scaling unverified.",
    nullptr, 0U, &Msd80Poll};

const CanProfile kBmwMss60Profile{
    "bmw_mss60_obd", "BMW MSS60 S65 OBD", "BMW MSS60 S65",
    "D-CAN individual 0x22 (trial)", CanProfileVerification::Experimental, 500000U,
    "https://github.com/handmade0octopus/gauge.s-sorek.uk/blob/8b4dd1682fc6373f30874cedd91eb60955afa0e3/definitions/2-CAN-2007-up/MSS60_S65_M3.json",
    "Gauge.S 8b4dd16", "Transmits diagnostic requests. ECU support and scaling unverified.",
    nullptr, 0U, &Mss60Poll};

const CanProfile kBmwMsv70Profile{
    "bmw_msv70_obd", "BMW MSV70 OBD", "BMW MSV70",
    "D-CAN individual 0x22 (trial)", CanProfileVerification::Experimental, 500000U,
    "https://github.com/handmade0octopus/gauge.s-sorek.uk/blob/8b4dd1682fc6373f30874cedd91eb60955afa0e3/definitions/2-CAN-2007-up/MSV70.json",
    "Gauge.S 8b4dd16", "Transmits diagnostic requests. ECU support and scaling unverified.",
    nullptr, 0U, &Msv70Poll};

const CanProfile kBmwMsv80Profile{
    "bmw_msv80_obd", "BMW MSV80 OBD", "BMW MSV80",
    "D-CAN individual 0x22 (trial)", CanProfileVerification::Experimental, 500000U,
    "https://github.com/handmade0octopus/gauge.s-sorek.uk/blob/8b4dd1682fc6373f30874cedd91eb60955afa0e3/definitions/2-CAN-2007-up/MSV80.json",
    "Gauge.S 8b4dd16", "Transmits diagnostic requests. ECU support and scaling unverified.",
    nullptr, 0U, &Msv80Poll};
