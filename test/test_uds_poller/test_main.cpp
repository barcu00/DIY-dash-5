#include <cstring>
#include <vector>

#include <unity.h>

#include "can/can_frame.h"
#include "ecu/can_profile_registry.h"
#include "ecu/ecu_can_decoder.h"
#include "ecu/uds_poller.h"
#include "telemetry/vehicle_state.h"

namespace {
struct RecordingSender : CanSender {
    std::vector<CanFrame> sent;
    bool accept = true;
    bool send(const CanFrame& frame) override {
        if (!accept) return false;
        sent.push_back(frame);
        return true;
    }
};

CanFrame answer(std::initializer_list<uint8_t> bytes) {
    CanFrame frame{};
    frame.id = 0x612U;
    frame.dlc = 8U;
    std::memset(frame.data, 0xFF, sizeof(frame.data));
    frame.data[0] = 0xF1U;
    std::size_t i = 1U;
    for (uint8_t b : bytes) frame.data[i++] = b;
    return frame;
}

void assertSent(const CanFrame& frame, std::initializer_list<uint8_t> bytes) {
    TEST_ASSERT_EQUAL_HEX32(0x6F1U, frame.id);
    TEST_ASSERT_EQUAL_UINT8(8U, frame.dlc);
    TEST_ASSERT_EQUAL_HEX8(0x12U, frame.data[0]);
    std::size_t i = 1U;
    for (uint8_t b : bytes) TEST_ASSERT_EQUAL_HEX8(b, frame.data[i++]);
}

const UdsPollSpec& dde7() {
    return *CanProfileRegistry::find("bmw_dde7_obd_experimental")->uds;
}

// Brings the poller to the Polling state for the DDE7 profile.
void handshake(UdsPoller& poller, RecordingSender& sender) {
    poller.select(&dde7(), &sender, 0U);
    poller.service(0U);
    assertSent(sender.sent.back(), {0x02U, 0x10U, 0x03U});
    TEST_ASSERT_TRUE(poller.accept(answer({0x02U, 0x50U, 0x03U}), 5U));
    assertSent(sender.sent.back(), {0x04U, 0x2CU, 0x03U, 0xF3U, 0x03U});
    // Nothing defined yet: the ECU rejects the clear, define anyway.
    poller.accept(answer({0x03U, 0x7FU, 0x2CU, 0x31U}), 6U);
    // 4 + 11 records * 4 = 48 bytes: first frame, then 8 consecutive.
    assertSent(sender.sent.back(), {0x10U, 48U, 0x2CU, 0x01U, 0xF3U, 0x03U, 0x59U});
    const std::size_t before = sender.sent.size();
    poller.accept(answer({0x30U, 0x00U, 0x00U}), 7U);
    TEST_ASSERT_EQUAL_UINT32(before + 8U, sender.sent.size());
    assertSent(sender.sent[before], {0x21U, 0x55U, 0x01U, 0x02U, 0x48U, 0x41U, 0x01U});
    assertSent(sender.sent.back(), {0x28U, 0x01U});
    poller.accept(answer({0x02U, 0x6CU, 0x01U}), 8U);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(UdsPollState::Polling),
                            static_cast<uint8_t>(poller.status().state));
}
}  // namespace

void test_handshake_defines_the_dynamic_did() {
    UdsPoller poller;
    RecordingSender sender;
    handshake(poller, sender);
}

void test_poll_answer_is_reassembled_and_decoded() {
    UdsPoller poller;
    RecordingSender sender;
    handshake(poller, sender);
    poller.service(9U);
    assertSent(sender.sent.back(), {0x03U, 0x22U, 0xF3U, 0x03U});

    // 62 F3 03 + 21 data bytes = 24: first frame + 4 consecutive frames.
    uint8_t data[21]{};
    data[0] = 0x1FU; data[1] = 0x40U;   // RPM 8000 * 0.5 = 4000
    data[14] = 0x80U; data[15] = 0x00U; // pedal 32768 * 0.001526 = 50.0
    data[20] = 130U;                    // coolant 90
    const uint8_t message[24] = {0x62U, 0xF3U, 0x03U};
    uint8_t full[24];
    std::memcpy(full, message, 3U);
    std::memcpy(full + 3, data, sizeof(data));

    TEST_ASSERT_TRUE(poller.accept(answer({0x10U, 24U, full[0], full[1], full[2], full[3], full[4]}), 10U));
    assertSent(sender.sent.back(), {0x30U, 0x00U, 0x00U});  // our flow control
    const uint8_t* out = nullptr;
    std::size_t length = 0U;
    std::size_t position = 5U;
    for (uint8_t sequence = 1U; position < sizeof(full); ++sequence) {
        CanFrame frame = answer({static_cast<uint8_t>(0x20U | sequence)});
        for (std::size_t i = 0U; i < 6U && position < sizeof(full); ++i)
            frame.data[2 + i] = full[position++];
        poller.accept(frame, 11U);
        if (position < sizeof(full)) TEST_ASSERT_FALSE(poller.takeData(out, length));
    }
    TEST_ASSERT_TRUE(poller.takeData(out, length));
    TEST_ASSERT_EQUAL_UINT32(21U, length);
    TEST_ASSERT_EQUAL_UINT32(1U, poller.status().responses);

    EcuCanDecoder decoder(CanProfileRegistry::find("bmw_dde7_obd_experimental"));
    VehicleState state;
    state.reset(DataSource::Can);
    TEST_ASSERT_TRUE(decoder.decodePayload(out, length, state, 12U));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 4000.0f, state.get(ParameterId::Rpm).value);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 50.0f, state.get(ParameterId::AcceleratorPosition).value);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 90.0f, state.get(ParameterId::Clt).value);

    // Next request only after the poll interval.
    const std::size_t sent = sender.sent.size();
    poller.service(12U);
    TEST_ASSERT_EQUAL_UINT32(sent, sender.sent.size());
    poller.service(31U);
    assertSent(sender.sent.back(), {0x03U, 0x22U, 0xF3U, 0x03U});
}

void test_wrong_length_answer_and_timeouts_restart_the_session() {
    UdsPoller poller;
    RecordingSender sender;
    handshake(poller, sender);
    poller.service(9U);
    poller.accept(answer({0x05U, 0x62U, 0xF3U, 0x03U, 0x00U, 0x00U}), 10U);
    const uint8_t* out = nullptr;
    std::size_t length = 0U;
    TEST_ASSERT_FALSE(poller.takeData(out, length));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(UdsPollState::Backoff),
                            static_cast<uint8_t>(poller.status().state));
    poller.service(10U + UdsPoller::kRetryMs);
    assertSent(sender.sent.back(), {0x02U, 0x10U, 0x03U});

    // No answer: give up after the response timeout, retry later.
    const uint32_t start = 10U + UdsPoller::kRetryMs;
    poller.service(start + UdsPoller::kResponseTimeoutMs);
    TEST_ASSERT_EQUAL_UINT32(2U, poller.status().failures);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(UdsPollState::Backoff),
                            static_cast<uint8_t>(poller.status().state));
}

void test_response_pending_extends_the_wait() {
    UdsPoller poller;
    RecordingSender sender;
    poller.select(&dde7(), &sender, 0U);
    poller.service(0U);
    poller.accept(answer({0x03U, 0x7FU, 0x10U, 0x78U}), 500U);
    poller.service(1200U);  // past the normal timeout, still pending
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(UdsPollState::Session),
                            static_cast<uint8_t>(poller.status().state));
    poller.accept(answer({0x02U, 0x50U, 0x03U}), 1300U);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(UdsPollState::ClearDid),
                            static_cast<uint8_t>(poller.status().state));
}

void test_slow_retries_after_repeated_failures() {
    UdsPoller poller;
    RecordingSender sender;
    poller.select(&dde7(), &sender, 0U);
    uint32_t now = 0U;
    for (uint32_t i = 0U; i <= UdsPoller::kFastRetries; ++i) {
        poller.service(now);  // sends the session request
        now += UdsPoller::kResponseTimeoutMs;
        poller.service(now);  // times out
        now += UdsPoller::kRetryMs;
    }
    const std::size_t sent = sender.sent.size();
    poller.service(now);  // slow retry: not yet
    TEST_ASSERT_EQUAL_UINT32(sent, sender.sent.size());
    poller.service(now - UdsPoller::kRetryMs + UdsPoller::kSlowRetryMs);
    TEST_ASSERT_EQUAL_UINT32(sent + 1U, sender.sent.size());
}

void test_other_frames_are_not_consumed_and_disabled_poller_is_silent() {
    UdsPoller poller;
    RecordingSender sender;
    CanFrame other = answer({0x02U, 0x50U, 0x03U});
    other.id = 0x316U;
    TEST_ASSERT_FALSE(poller.accept(other, 0U));
    poller.service(0U);
    TEST_ASSERT_EQUAL_UINT32(0U, sender.sent.size());
    poller.select(&dde7(), &sender, 0U);
    TEST_ASSERT_FALSE(poller.accept(other, 0U));
}

void test_obd_profiles_have_consistent_offsets() {
    for (const char* id : {"bmw_dde7_obd_experimental", "bmw_n55_obd_experimental", "bmw_b58_obd"}) {
        const CanProfile* profile = CanProfileRegistry::find(id);
        TEST_ASSERT_NOT_NULL(profile);
        TEST_ASSERT_NOT_NULL(profile->uds);
        const UdsPollSpec& spec = *profile->uds;
        std::size_t total = 0U;
        for (std::size_t i = 0U; i < spec.record_count; ++i) total += spec.records[i].length;
        TEST_ASSERT_TRUE(4U + spec.record_count * 4U <= UdsPoller::kMaxMessage);
        TEST_ASSERT_EQUAL_UINT32(spec.record_count, spec.signal_count);
        // Each signal starts where its record starts and has its width.
        std::size_t offset = 0U;
        for (std::size_t i = 0U; i < spec.signal_count; ++i) {
            TEST_ASSERT_EQUAL_UINT32(offset, spec.signals[i].byte_offset);
            const std::size_t width =
                spec.signals[i].raw_type == RawType::Unsigned8 ||
                        spec.signals[i].raw_type == RawType::Signed8 ? 1U : 2U;
            TEST_ASSERT_EQUAL_UINT32(spec.records[i].length, width);
            offset += spec.records[i].length;
        }
        TEST_ASSERT_EQUAL_UINT32(total, offset);
    }
}

void test_individual_reads_match_identifier_and_skip_unsupported() {
    RecordingSender sender;
    UdsPoller poller;
    const auto* p = CanProfileRegistry::find("bmw_msd80_obd");
    poller.select(p->uds, &sender, 0);
    poller.service(0);
    assertSent(sender.sent.back(), {3, 0x22, 0x48, 7});
    const uint8_t* data = nullptr;
    size_t length = 0;
    poller.accept(answer({5,0x62,0x48,8,0x0b,0xb8}), 1);
    TEST_ASSERT_FALSE(poller.takeData(data, length));
    poller.accept(answer({5,0x62,0x48,7,0x0b,0xb8}), 2);
    TEST_ASSERT_TRUE(poller.takeData(data, length));
    EcuCanDecoder decoder(p);
    VehicleState state;
    TEST_ASSERT_TRUE(decoder.decodePayload(data, length, state, 2));
    TEST_ASSERT_EQUAL_FLOAT(3000, state.get(ParameterId::Rpm).value);
    poller.service(50);
    assertSent(sender.sent.back(), {3,0x22,0x42,3});
    poller.accept(answer({3,0x7f,0x22,0x31}), 51);
    poller.service(100);
    assertSent(sender.sent.back(), {3,0x22,0x46,0});
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_individual_reads_match_identifier_and_skip_unsupported);
    RUN_TEST(test_handshake_defines_the_dynamic_did);
    RUN_TEST(test_poll_answer_is_reassembled_and_decoded);
    RUN_TEST(test_wrong_length_answer_and_timeouts_restart_the_session);
    RUN_TEST(test_response_pending_extends_the_wait);
    RUN_TEST(test_slow_retries_after_repeated_failures);
    RUN_TEST(test_other_frames_are_not_consumed_and_disabled_poller_is_silent);
    RUN_TEST(test_obd_profiles_have_consistent_offsets);
    return UNITY_END();
}
