#pragma once

#include "ecu/custom_profile.h"
#include "logging/log_settings.h"
#include "settings/app_config.h"

// Small, native-testable transaction boundary used by the Wi-Fi portal.
// The main AppConfig is the commit record. If its verified write fails, all
// participating stores are restored before the request returns an error.
class WebConfigTransactionStore {
public:
    virtual ~WebConfigTransactionStore() = default;
    virtual bool saveCustom(const CustomCanProfile& value) = 0;
    virtual bool eraseCustom() = 0;
    virtual bool saveLogging(const LogSettings& value) = 0;
    virtual bool eraseLogging() = 0;
    virtual bool saveConfig(const AppConfig& value) = 0;
};

struct WebConfigRollbackState {
    AppConfig config = AppConfig::defaults();
    LogSettings logging{};
    CustomCanProfile custom{};
    bool has_logging = false;
    bool has_custom = false;
};

struct WebConfigTransactionResult {
    bool saved = false;
    bool rollback_complete = true;
};

inline bool restoreWebLogging(WebConfigTransactionStore& store,
                              const WebConfigRollbackState& previous) {
    return previous.has_logging ? store.saveLogging(previous.logging)
                                : store.eraseLogging();
}

inline bool restoreWebCustom(WebConfigTransactionStore& store,
                             const WebConfigRollbackState& previous) {
    return previous.has_custom ? store.saveCustom(previous.custom)
                               : store.eraseCustom();
}

inline WebConfigTransactionResult commitWebConfigTransaction(
    WebConfigTransactionStore& store, const AppConfig& candidate,
    const LogSettings& logging, const CustomCanProfile* custom,
    const WebConfigRollbackState& previous) {
    WebConfigTransactionResult result{};
    const bool touches_custom = custom != nullptr;

    if (touches_custom && !store.saveCustom(*custom)) {
        result.rollback_complete = restoreWebCustom(store, previous);
        return result;
    }
    if (!store.saveLogging(logging)) {
        bool restored = restoreWebLogging(store, previous);
        if (touches_custom) restored = restoreWebCustom(store, previous) && restored;
        result.rollback_complete = restored;
        return result;
    }
    if (!store.saveConfig(candidate)) {
        bool restored = store.saveConfig(previous.config);
        restored = restoreWebLogging(store, previous) && restored;
        if (touches_custom) restored = restoreWebCustom(store, previous) && restored;
        result.rollback_complete = restored;
        return result;
    }
    result.saved = true;
    return result;
}
