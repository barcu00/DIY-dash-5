#pragma once

#include "ecu/custom_profile.h"
#include "logging/log_settings.h"
#include "settings/app_config.h"

struct WebConfigJournal {
    static constexpr uint32_t kMagic = 0x57434647U;
    uint32_t magic = kMagic;
    AppConfig config{};
    LogSettings logging{};
    CustomCanProfile custom{};
    bool touches_custom = false;
};

class NvsWebTransactionStore {
public:
    bool save(const AppConfig& config, const LogSettings& logging,
              const CustomCanProfile* custom);
    bool load(WebConfigJournal& journal);
    bool clear();
};
