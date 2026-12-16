#include <cstring>

#include <unity.h>

// Production changes caught: a copied profile decoding differently from
// the built-in one, flags or 29-bit IDs lost on the way to the decoder,
// invalid user definitions accepted, frames left behind or signals
// pointing at the wrong frame after edits.

#include "can/can_frame.h"
#include "ecu/can_profile_registry.h"
#include "ecu/custom_profile.h"
#include "ecu/ecu_can_decoder.h"
#include "ecu/profiles/profile_declarations.h"
#include "telemetry/vehicle_state.h"

namespace {
CustomCanProfile profile;
CustomProfileRuntime runtime;
}  // namespace

void test_copied_rusefi_profile_decodes_like_the_built_in_one() {
    const std::size_t skipped = copyProfileToCustom(kRusefiVerboseProfile, profile);
    TEST_ASSERT_EQUAL_UINT32(0U, skipped);
    char error[64] = "";
    TEST_ASSERT_TRUE_MESSAGE(validateCustomProfile(profile, error, sizeof(error)), error);
    TEST_ASSERT_TRUE(runtime.build(profile));

    // 0x201: RPM 6840 (LE), timing 0x0258*0.02 = 12 deg.
    const CanFrame frame{0x201U, 8U, {0xB8U, 0x1AU, 0x58U, 0x02U, 0U, 0U, 137U, 0U}, false, false};
    VehicleState built_in_state;
    VehicleState custom_state;
    EcuCanDecoder built_in(&kRusefiVerboseProfile);
    EcuCanDecoder custom(&runtime.profile());
    TEST_ASSERT_TRUE(built_in.decode(frame, built_in_state, 10U));
    TEST_ASSERT_TRUE(custom.decode(frame, custom_state, 10U));
    for (const ParameterId id : {ParameterId::Rpm, ParameterId::Speed, ParameterId::IgnitionTiming}) {
        TEST_ASSERT_TRUE(custom_state.get(id).valid);
        TEST_ASSERT_FLOAT_WITHIN(0.001f, built_in_state.get(id).value, custom_state.get(id).value);
    }
    // Status flags (0x200 byte 4): check engine is bit 3.
    const CanFrame status{0x200U, 8U, {0U, 0U, 0U, 0U, 0x08U, 3U, 0U, 0U}, false, false};
    TEST_ASSERT_TRUE(custom.decode(status, custom_state, 20U));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, custom_state.get(ParameterId::CheckEngine).value);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, custom_state.get(ParameterId::FuelPumpActive).value);
}

void test_extended_id_inverted_flag_and_big_endian_value() {
    profile = CustomCanProfile{};
    const int frame = customFrameIndex(profile, 0x18FF0001U, true, 4U);
    TEST_ASSERT_EQUAL(0, frame);
    CustomSignal value{};
    value.frame = 0U;
    value.parameter = static_cast<uint8_t>(ParameterId::OilPressure);
    value.byte_offset = 0U;
    value.raw_type = RawType::Unsigned16;
    value.byte_order = ByteOrder::Big;
    value.scale = 0.01f;
    value.minimum = 0.0f;
    value.maximum = 20.0f;
    CustomSignal flag{};
    flag.frame = 0U;
    flag.parameter = static_cast<uint8_t>(ParameterId::BrakePressed);
    flag.byte_offset = 3U;
    flag.kind = CustomSignalKind::Flag;
    flag.bit = 7U;
    flag.inverted = true;
    profile.signals[0] = value;
    profile.signals[1] = flag;
    profile.signal_count = 2U;
    TEST_ASSERT_TRUE(runtime.build(profile));
    EcuCanDecoder decoder(&runtime.profile());
    VehicleState state;
    const CanFrame extended{0x18FF0001U, 4U, {0x01U, 0xF4U, 0U, 0x00U}, true, false};
    TEST_ASSERT_TRUE(decoder.decode(extended, state, 5U));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 5.0f, state.get(ParameterId::OilPressure).value);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, state.get(ParameterId::BrakePressed).value);
    const CanFrame standard{0x0001U, 4U, {0x01U, 0xF4U, 0U, 0x80U}, false, false};
    TEST_ASSERT_FALSE(decoder.decode(standard, state, 6U));
}

void test_validation_rejects_bad_definitions() {
    char error[64];
    profile = CustomCanProfile{};
    customFrameIndex(profile, 0x800U, false, 8U);  // above 11 bits
    profile.signal_count = 1U;
    TEST_ASSERT_FALSE(validateCustomProfile(profile, error, sizeof(error)));
    TEST_ASSERT_EQUAL_STRING("Frame 1: CAN ID out of range", error);

    profile.frames[0].id = 0x100U;
    profile.signals[0].byte_offset = 7U;
    profile.signals[0].raw_type = RawType::Unsigned16;
    TEST_ASSERT_FALSE(validateCustomProfile(profile, error, sizeof(error)));
    TEST_ASSERT_EQUAL_STRING("Signal 1: bytes outside the frame", error);

    profile.signals[0].byte_offset = 0U;
    profile.signals[0].scale = 0.0f;
    TEST_ASSERT_FALSE(validateCustomProfile(profile, error, sizeof(error)));
    profile.signals[0].scale = 1.0f;
    TEST_ASSERT_TRUE(validateCustomProfile(profile, error, sizeof(error)));
}

void test_moving_and_removing_signals_keeps_frames_consistent() {
    profile = CustomCanProfile{};
    TEST_ASSERT_TRUE(addCustomSignal(profile, 0U));       // frame 0x100
    TEST_ASSERT_TRUE(addCustomSignal(profile, 0U));       // same frame
    TEST_ASSERT_TRUE(moveCustomSignal(profile, 1U, 0x316U, false));
    TEST_ASSERT_EQUAL_UINT8(2U, profile.frame_count);
    TEST_ASSERT_EQUAL_HEX32(0x316U, profile.frames[profile.signals[1].frame].id);
    TEST_ASSERT_TRUE(moveCustomSignal(profile, 0U, 0x316U, false));
    TEST_ASSERT_EQUAL_UINT8(1U, profile.frame_count);  // 0x100 dropped
    TEST_ASSERT_EQUAL_UINT8(0U, profile.signals[0].frame);
    TEST_ASSERT_TRUE(removeCustomSignal(profile, 0U));
    TEST_ASSERT_EQUAL_UINT8(1U, profile.signal_count);
    TEST_ASSERT_TRUE(removeCustomSignal(profile, 0U));
    TEST_ASSERT_EQUAL_UINT8(0U, profile.frame_count);
}

void test_copy_skips_bit_field_values_it_cannot_express() {
    CustomCanProfile profile{};
    // F30: RPM, pedal, battery, gear are bit fields; five 2-bit states.
    TEST_ASSERT_EQUAL_UINT32(9U, copyProfileToCustom(
        *CanProfileRegistry::find("bmw_f30_petrol_experimental"), profile));
    TEST_ASSERT_EQUAL_UINT32(4U, profile.signal_count);
    char error[64] = "";
    TEST_ASSERT_TRUE_MESSAGE(validateCustomProfile(profile, error, sizeof(error)), error);
}

void test_registry_lists_and_finds_the_custom_profile_only_while_set() {
    const std::size_t built_in = CanProfileRegistry::count();
    copyProfileToCustom(kBmwMs43StockProfile, profile);
    TEST_ASSERT_TRUE(runtime.build(profile));
    CanProfileRegistry::setCustom(&runtime.profile());
    TEST_ASSERT_EQUAL_UINT32(built_in + 1U, CanProfileRegistry::count());
    TEST_ASSERT_EQUAL_PTR(&runtime.profile(), CanProfileRegistry::find("custom"));
    TEST_ASSERT_EQUAL_PTR(&runtime.profile(), CanProfileRegistry::at(built_in));
    CanProfileRegistry::setCustom(nullptr);
    TEST_ASSERT_EQUAL_UINT32(built_in, CanProfileRegistry::count());
    TEST_ASSERT_NULL(CanProfileRegistry::find("custom"));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_copied_rusefi_profile_decodes_like_the_built_in_one);
    RUN_TEST(test_extended_id_inverted_flag_and_big_endian_value);
    RUN_TEST(test_validation_rejects_bad_definitions);
    RUN_TEST(test_moving_and_removing_signals_keeps_frames_consistent);
    RUN_TEST(test_copy_skips_bit_field_values_it_cannot_express);
    RUN_TEST(test_registry_lists_and_finds_the_custom_profile_only_while_set);
    return UNITY_END();
}
