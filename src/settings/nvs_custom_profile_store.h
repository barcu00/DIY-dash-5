#pragma once

#include "ecu/custom_profile.h"

// The CUSTOM CAN profile on the "dashcfg" partition, in its own namespace.
class NvsCustomProfileStore {
public:
    bool load(CustomCanProfile& profile);
    bool save(const CustomCanProfile& profile);
    bool erase();

    static constexpr const char* kNamespace = "canprof";
    static constexpr const char* kKey = "custom";
};
