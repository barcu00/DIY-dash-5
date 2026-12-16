#pragma once

#include "can/can_frame.h"

class CanSender {
public:
    virtual ~CanSender() = default;
    // Queues one frame; false when it cannot be queued right now.
    virtual bool send(const CanFrame& frame) = 0;
};
