#include "ecu/uds_poller.h"

#include <cstring>

namespace {
constexpr uint8_t kPadding = 0xFFU;
constexpr uint8_t kNegative = 0x7FU;
constexpr uint8_t kResponsePending = 0x78U;

bool due(uint32_t now_ms, uint32_t at_ms) {
    return static_cast<int32_t>(now_ms - at_ms) >= 0;
}
}  // namespace

void UdsPoller::select(const UdsPollSpec* spec, CanSender* sender,
                       uint32_t now_ms) {
    record_ = 0U;
    spec_ = spec && spec->individual_reads &&
            (!spec->records || !spec->record_count || spec->record_count != spec->signal_count)
            ? nullptr : spec;
    sender_ = sender;
    status_ = UdsPollStatus{};
    consecutive_failures_ = 0U;
    tx_active_ = rx_active_ = awaiting_ = false;
    data_ = nullptr;
    if (!active()) return;
    status_.state = UdsPollState::Backoff;
    deadline_ms_ = now_ms;  // start right away
}

std::size_t UdsPoller::expectedDataLength() const {
    std::size_t total = 0U;
    for (std::size_t i = 0U; i < spec_->record_count; ++i)
        total += spec_->records[i].length;
    return total;
}

bool UdsPoller::sendFrame(const uint8_t* payload, std::size_t length) {
    CanFrame frame{};
    frame.id = spec_->request_id;
    frame.dlc = 8U;
    std::memset(frame.data, kPadding, sizeof(frame.data));
    frame.data[0] = spec_->target_address;
    std::memcpy(frame.data + 1, payload, length);
    return sender_->send(frame);
}

bool UdsPoller::sendMessage(const uint8_t* message, std::size_t length,
                            uint32_t now_ms) {
    if (length == 0U || length > kMaxMessage) return false;
    std::memcpy(tx_, message, length);
    tx_length_ = length;
    if (length <= 6U) {
        uint8_t single[7]{};
        single[0] = static_cast<uint8_t>(length);
        std::memcpy(single + 1, message, length);
        tx_active_ = false;
        return sendFrame(single, length + 1U);
    }
    uint8_t first[7]{};
    first[0] = static_cast<uint8_t>(0x10U | ((length >> 8U) & 0x0FU));
    first[1] = static_cast<uint8_t>(length & 0xFFU);
    std::memcpy(first + 2, message, 5U);
    tx_position_ = 5U;
    tx_sequence_ = 1U;
    tx_active_ = true;
    tx_wait_flow_ = true;
    tx_next_ms_ = now_ms;
    return sendFrame(first, 7U);
}

void UdsPoller::sendConsecutive(uint32_t now_ms) {
    while (tx_active_ && !tx_wait_flow_ && due(now_ms, tx_next_ms_)) {
        uint8_t frame[7]{};
        const std::size_t chunk = tx_length_ - tx_position_ < 6U
                                      ? tx_length_ - tx_position_
                                      : 6U;
        frame[0] = static_cast<uint8_t>(0x20U | (tx_sequence_ & 0x0FU));
        std::memcpy(frame + 1, tx_ + tx_position_, chunk);
        if (!sendFrame(frame, chunk + 1U)) return;  // queue full: retry later
        tx_position_ += chunk;
        ++tx_sequence_;
        if (tx_position_ >= tx_length_) {
            tx_active_ = false;
            return;
        }
        if (tx_block_size_ != 0U && ++tx_block_sent_ >= tx_block_size_) {
            tx_wait_flow_ = true;
            return;
        }
        if (tx_separation_ms_ != 0U) {
            // 0xF1..0xF9 are 100..900 us: one loop tick is enough.
            tx_next_ms_ = now_ms + (tx_separation_ms_ <= 0x7FU ? tx_separation_ms_ : 1U);
            return;
        }
    }
}

void UdsPoller::sendFlowControl() {
    const uint8_t flow[3] = {0x30U, 0x00U, 0x00U};  // clear to send, no limits
    sendFrame(flow, sizeof(flow));
}

void UdsPoller::startRequest(UdsPollState state, uint32_t now_ms) {
    uint8_t message[kMaxMessage]{};
    std::size_t length = 0U;
    const uint8_t hi = static_cast<uint8_t>(spec_->dynamic_did >> 8U);
    const uint8_t lo = static_cast<uint8_t>(spec_->dynamic_did & 0xFFU);
    switch (state) {
        case UdsPollState::Session:
            message[0] = 0x10U; message[1] = 0x03U; length = 2U;
            break;
        case UdsPollState::ClearDid:
            message[0] = 0x2CU; message[1] = 0x03U; message[2] = hi; message[3] = lo;
            length = 4U;
            break;
        case UdsPollState::DefineDid:
            message[0] = 0x2CU; message[1] = 0x01U; message[2] = hi; message[3] = lo;
            length = 4U;
            for (std::size_t i = 0U; i < spec_->record_count && length + 4U <= kMaxMessage; ++i) {
                message[length++] = static_cast<uint8_t>(spec_->records[i].did >> 8U);
                message[length++] = static_cast<uint8_t>(spec_->records[i].did & 0xFFU);
                message[length++] = 0x01U;  // from the first byte of the source DID
                message[length++] = spec_->records[i].length;
            }
            break;
        case UdsPollState::Polling:
            message[0] = 0x22U; message[1] = hi; message[2] = lo; length = 3U;
            if (spec_->individual_reads) {
                const auto did = spec_->records[record_].did;
                message[1] = static_cast<uint8_t>(did >> 8);
                message[2] = static_cast<uint8_t>(did);
            }
            break;
        default:
            return;
    }
    status_.state = state;
    rx_active_ = false;
    awaiting_ = true;
    deadline_ms_ = now_ms + kResponseTimeoutMs;
    next_poll_ms_ = now_ms + spec_->poll_interval_ms;
    if (!sendMessage(message, length, now_ms)) fail(now_ms);
}

void UdsPoller::fail(uint32_t now_ms) {
    if (spec_->individual_reads) record_ = (record_ + 1U) % spec_->record_count;
    ++status_.failures;
    ++consecutive_failures_;
    awaiting_ = tx_active_ = rx_active_ = false;
    status_.state = UdsPollState::Backoff;
    deadline_ms_ = now_ms + (consecutive_failures_ > kFastRetries ? kSlowRetryMs : kRetryMs);
}

void UdsPoller::service(uint32_t now_ms) {
    data_ = nullptr;
    if (!active()) return;
    if (tx_active_) sendConsecutive(now_ms);
    if (status_.state == UdsPollState::Backoff) {
        if (due(now_ms, deadline_ms_)) startRequest(spec_->individual_reads ? UdsPollState::Polling : UdsPollState::Session, now_ms);
        return;
    }
    if (awaiting_) {
        if (due(now_ms, deadline_ms_)) fail(now_ms);
        return;
    }
    if (status_.state == UdsPollState::Polling && due(now_ms, next_poll_ms_))
        startRequest(UdsPollState::Polling, now_ms);
}

bool UdsPoller::accept(const CanFrame& frame, uint32_t now_ms) {
    data_ = nullptr;
    if (!active() || frame.extended || frame.remote ||
        frame.id != spec_->response_id) {
        return false;
    }
    if (frame.dlc < 2U || frame.data[0] != spec_->tester_address) return true;
    const uint8_t pci = frame.data[1];
    switch (pci >> 4U) {
        case 0x0U: {  // single frame
            const std::size_t length = pci & 0x0FU;
            if (length == 0U || length > 6U || frame.dlc < 2U + length) return true;
            std::memcpy(rx_, frame.data + 2, length);
            rx_active_ = false;
            handleMessage(rx_, length, now_ms);
            return true;
        }
        case 0x1U: {  // first frame
            const std::size_t length =
                (static_cast<std::size_t>(pci & 0x0FU) << 8U) | frame.data[2];
            if (frame.dlc < 8U || length <= 6U || length > kMaxMessage) {
                rx_active_ = false;
                return true;
            }
            std::memcpy(rx_, frame.data + 3, 5U);
            rx_length_ = length;
            rx_position_ = 5U;
            rx_sequence_ = 1U;
            rx_active_ = true;
            sendFlowControl();
            return true;
        }
        case 0x2U: {  // consecutive frame
            if (!rx_active_) return true;
            if ((pci & 0x0FU) != (rx_sequence_ & 0x0FU)) {
                rx_active_ = false;
                fail(now_ms);
                return true;
            }
            const std::size_t chunk = rx_length_ - rx_position_ < 6U
                                          ? rx_length_ - rx_position_
                                          : 6U;
            if (frame.dlc < 2U + chunk) return true;
            std::memcpy(rx_ + rx_position_, frame.data + 2, chunk);
            rx_position_ += chunk;
            ++rx_sequence_;
            if (rx_position_ >= rx_length_) {
                rx_active_ = false;
                handleMessage(rx_, rx_length_, now_ms);
            }
            return true;
        }
        case 0x3U: {  // flow control for our multi-frame request
            if (!tx_active_ || !tx_wait_flow_) return true;
            const uint8_t flag = pci & 0x0FU;
            if (flag == 0U) {
                tx_block_size_ = frame.data[2];
                tx_separation_ms_ = frame.data[3];
                tx_block_sent_ = 0U;
                tx_wait_flow_ = false;
                tx_next_ms_ = now_ms;
                sendConsecutive(now_ms);
            } else if (flag == 1U) {
                deadline_ms_ = now_ms + kResponseTimeoutMs;  // wait
            } else {
                fail(now_ms);  // overflow / abort
            }
            return true;
        }
        default:
            return true;
    }
}

void UdsPoller::handleMessage(const uint8_t* message, std::size_t length,
                              uint32_t now_ms) {
    if (!awaiting_ || length == 0U) return;
    if (message[0] == kNegative) {
        if (length < 3U || (spec_->individual_reads && message[1] != 0x22U)) return;
        if (message[2] == kResponsePending) {
            deadline_ms_ = now_ms + kPendingTimeoutMs;
            return;
        }
        status_.last_negative = message[2];
        if (spec_->individual_reads && message[2] == 0x31U) {
            awaiting_ = false;
            ++status_.failures;
            record_ = (record_ + 1U) % spec_->record_count;
            return;
        }
        if (status_.state == UdsPollState::ClearDid) {
            // Nothing to clear (first start): define anyway.
            startRequest(UdsPollState::DefineDid, now_ms);
        } else {
            fail(now_ms);
        }
        return;
    }
    const uint8_t hi = static_cast<uint8_t>(spec_->dynamic_did >> 8U);
    const uint8_t lo = static_cast<uint8_t>(spec_->dynamic_did & 0xFFU);
    switch (status_.state) {
        case UdsPollState::Session:
            if (message[0] != 0x50U) return;
            startRequest(UdsPollState::ClearDid, now_ms);
            return;
        case UdsPollState::ClearDid:
            if (message[0] != 0x6CU) return;
            startRequest(UdsPollState::DefineDid, now_ms);
            return;
        case UdsPollState::DefineDid:
            if (message[0] != 0x6CU) return;
            awaiting_ = false;
            status_.state = UdsPollState::Polling;
            next_poll_ms_ = now_ms;
            return;
        case UdsPollState::Polling: {
            if (spec_->individual_reads) {
                const auto& r = spec_->records[record_];
                if (length < 3U || message[0] != 0x62U ||
                    (uint16_t(message[1]) << 8 | message[2]) != r.did) return;
                if (length != 3U + r.length) { fail(now_ms); return; }
                awaiting_ = false;
                consecutive_failures_ = 0U;
                ++status_.responses;
                data_ = message + 1;
                data_length_ = length - 1U;
                record_ = (record_ + 1U) % spec_->record_count;
                return;
            }
            if (message[0] != 0x62U || length < 3U || message[1] != hi || message[2] != lo)
                return;
            awaiting_ = false;
            if (length - 3U != expectedDataLength()) {
                fail(now_ms);
                return;
            }
            consecutive_failures_ = 0U;
            ++status_.responses;
            data_ = message + 3;
            data_length_ = length - 3U;
            return;
        }
        default:
            return;
    }
}

bool UdsPoller::takeData(const uint8_t*& data, std::size_t& length) {
    if (data_ == nullptr) return false;
    data = data_;
    length = data_length_;
    data_ = nullptr;
    return true;
}
