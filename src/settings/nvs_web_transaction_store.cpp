#include "settings/nvs_web_transaction_store.h"

#include <Preferences.h>

#include "logging/large_alloc.h"
#include "settings/nvs_config_backend.h"

namespace {
constexpr const char* kNamespace = "webtxn";
constexpr const char* kKey = "pending";
}

bool NvsWebTransactionStore::save(const AppConfig& config, const LogSettings& logging,
                                  const CustomCanProfile* custom) {
    WebConfigJournal* journal = createLarge<WebConfigJournal>();
    if (journal == nullptr) return false;
    journal->config = config;
    journal->logging = logging;
    journal->touches_custom = custom != nullptr;
    if (custom != nullptr) journal->custom = *custom;
    Preferences preferences;
    const bool opened = ensureNvsPartition(NvsConfigBackend::kPartition) &&
                        preferences.begin(kNamespace, false, NvsConfigBackend::kPartition);
    const bool ok = opened && preferences.putBytes(kKey, journal, sizeof(*journal)) == sizeof(*journal);
    if (opened) preferences.end();
    destroyLarge(journal);
    return ok;
}

bool NvsWebTransactionStore::load(WebConfigJournal& journal) {
    Preferences preferences;
    if (!ensureNvsPartition(NvsConfigBackend::kPartition) ||
        !preferences.begin(kNamespace, true, NvsConfigBackend::kPartition)) return false;
    const bool ok = preferences.getBytesLength(kKey) == sizeof(journal) &&
                    preferences.getBytes(kKey, &journal, sizeof(journal)) == sizeof(journal);
    preferences.end();
    return ok && journal.magic == WebConfigJournal::kMagic;
}

bool NvsWebTransactionStore::clear() {
    Preferences preferences;
    if (!ensureNvsPartition(NvsConfigBackend::kPartition) ||
        !preferences.begin(kNamespace, false, NvsConfigBackend::kPartition)) return false;
    const bool ok = preferences.remove(kKey) || preferences.getBytesLength(kKey) == 0U;
    preferences.end();
    return ok;
}
