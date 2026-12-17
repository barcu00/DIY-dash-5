#include "ecu/can_profile_registry.h"

#include <cstring>

#include "ecu/profiles/profile_declarations.h"

namespace {
const CanProfile* const kProfiles[] = {
    &kEcumasterEmuBlackProfile,
    &kRusefiVerboseProfile,
    &kMaxxEcuDefaultProfile,
    &kHaltechBroadcastProfile,
    &kSpeeduinoHaltechProfile,
    &kBmwMs43StockProfile,
    &kLinkGenericDashProfile,
    &kPsaC2VtsProfile,
    &kBmwF30PetrolProfile,
    &kBmwF30DieselProfile,
    &kBmwDde7ObdProfile,
    &kBmwN55ObdProfile,
    &kBmwFEngineProfile,
    &kBmwE46Profile,
    &kBmwE90Profile,
    &kBmwDde6Profile,
    &kBmwDde73Profile,
    &kBmwB58Profile,
    &kBmwMsd80Profile,
    &kBmwMss60Profile,
    &kBmwMsv70Profile,
    &kBmwMsv80Profile,
};
constexpr std::size_t kBuiltIn = sizeof(kProfiles) / sizeof(kProfiles[0]);
const CanProfile* custom_profile = nullptr;
}  // namespace

void CanProfileRegistry::setCustom(const CanProfile* profile) { custom_profile = profile; }
const CanProfile* CanProfileRegistry::custom() { return custom_profile; }

std::size_t CanProfileRegistry::count() {
    return kBuiltIn + (custom_profile != nullptr ? 1U : 0U);
}

const CanProfile* CanProfileRegistry::at(std::size_t index) {
    if (index < kBuiltIn) return kProfiles[index];
    return index == kBuiltIn ? custom_profile : nullptr;
}

const CanProfile* CanProfileRegistry::find(const char* id) {
    if (id == nullptr || id[0] == '\0') {
        return nullptr;
    }
    for (const CanProfile* profile : kProfiles) {
        if (std::strcmp(profile->id, id) == 0) {
            return profile;
        }
    }
    if (custom_profile != nullptr && std::strcmp(custom_profile->id, id) == 0)
        return custom_profile;
    return nullptr;
}
