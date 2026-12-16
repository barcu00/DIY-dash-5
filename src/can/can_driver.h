#pragma once

#include <cstdint>

#include "can/can_frame.h"
#include "can/can_sender.h"

struct CanHealth {
    uint32_t dropped_frames = 0U;  // rx_missed + rx_overrun since begin()
    uint32_t bus_errors = 0U;
    bool error_passive = false;
};

class CanDriver : public CanSender {
public:
    ~CanDriver();

    // acknowledge=false: listen-only. true: normal mode, the controller ACKs
    // frames. transmit=true also enables the TX queue (normal mode) for
    // diagnostic polling; otherwise nothing is ever sent.
    bool begin(uint32_t bitrate, bool acknowledge = false, bool transmit = false);
    bool poll(CanFrame& frame);
    bool send(const CanFrame& frame) override;
    void stop();

    bool running() const;
    uint32_t bitrate() const;
    uint32_t receivedFrames() const;
    uint32_t rejectedFrames() const;
    // Polled from the driver; cached so the UI can read it cheaply.
    CanHealth health() const;

private:
    bool running_ = false;
    bool transmit_ = false;
    uint32_t bitrate_ = 0U;
    uint32_t received_frames_ = 0U;
    uint32_t rejected_frames_ = 0U;
    mutable CanHealth health_{};
    mutable uint32_t health_polled_ms_ = 0U;
};
