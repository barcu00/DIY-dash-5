#pragma once

#include <cstddef>
#include <cstdint>

#include "can/can_frame.h"
#include "can/can_sender.h"
#include "ecu/can_profile.h"

enum class UdsPollState : uint8_t {
    Disabled,
    Session,
    ClearDid,
    DefineDid,
    Polling,
    Backoff,
};

struct UdsPollStatus {
    UdsPollState state = UdsPollState::Disabled;
    uint32_t responses = 0U;   // poll responses decoded
    uint32_t failures = 0U;    // timeouts and rejected answers
    uint8_t last_negative = 0U;  // last NRC (0x7F service code), 0 = none
};

// Active UDS polling over ISO-TP with BMW extended addressing. Pure logic:
// frames go out through CanSender, time comes from the caller.
class UdsPoller {
public:
    static constexpr std::size_t kMaxMessage = 256U;
    static constexpr uint32_t kResponseTimeoutMs = 1000U;
    static constexpr uint32_t kPendingTimeoutMs = 5000U;
    static constexpr uint32_t kRetryMs = 1000U;
    static constexpr uint32_t kSlowRetryMs = 10000U;  // ECU asleep/absent
    static constexpr uint32_t kFastRetries = 5U;

    // nullptr spec or sender disables polling.
    void select(const UdsPollSpec* spec, CanSender* sender, uint32_t now_ms);
    // Returns true when the frame is an ECU diagnostic answer (consumed).
    bool accept(const CanFrame& frame, uint32_t now_ms);
    void service(uint32_t now_ms);
    // A decoded poll answer: data after "62 <dyn did>" (individual reads retain the DID), valid until the next
    // accept()/service() call.
    bool takeData(const uint8_t*& data, std::size_t& length);

    UdsPollStatus status() const { return status_; }
    bool active() const { return spec_ != nullptr && sender_ != nullptr; }

private:
    void startRequest(UdsPollState state, uint32_t now_ms);
    bool sendMessage(const uint8_t* message, std::size_t length, uint32_t now_ms);
    void sendConsecutive(uint32_t now_ms);
    void sendFlowControl();
    void handleMessage(const uint8_t* message, std::size_t length, uint32_t now_ms);
    void fail(uint32_t now_ms);
    bool sendFrame(const uint8_t* payload, std::size_t length);
    std::size_t expectedDataLength() const;

    const UdsPollSpec* spec_ = nullptr;
    CanSender* sender_ = nullptr;
    UdsPollStatus status_{};
    std::size_t record_ = 0U;
    uint32_t deadline_ms_ = 0U;      // response timeout / backoff end
    uint32_t next_poll_ms_ = 0U;
    bool awaiting_ = false;          // request out, answer pending
    uint32_t consecutive_failures_ = 0U;

    // ISO-TP transmit.
    uint8_t tx_[kMaxMessage]{};
    std::size_t tx_length_ = 0U;
    std::size_t tx_position_ = 0U;
    uint8_t tx_sequence_ = 0U;
    bool tx_active_ = false;
    bool tx_wait_flow_ = false;
    uint8_t tx_block_size_ = 0U;
    uint8_t tx_block_sent_ = 0U;
    uint8_t tx_separation_ms_ = 0U;
    uint32_t tx_next_ms_ = 0U;

    // ISO-TP receive.
    uint8_t rx_[kMaxMessage]{};
    std::size_t rx_length_ = 0U;
    std::size_t rx_position_ = 0U;
    uint8_t rx_sequence_ = 0U;
    bool rx_active_ = false;

    const uint8_t* data_ = nullptr;
    std::size_t data_length_ = 0U;
};
