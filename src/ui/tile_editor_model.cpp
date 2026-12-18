#include "tile_editor_model.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "telemetry/parameter_registry.h"
#include "ui/dashboard_layout.h"

namespace {
const TileConfig* tileAt(const AppConfig& config, TileAddress address) {
    auto tiles = activeTiles(config, address.page);
    return address.slot < tiles.size() ? &tiles[address.slot] : nullptr;
}

TileConfig* tileAt(AppConfig& config, TileAddress address) {
    auto tiles = activeTiles(config, address.page);
    return address.slot < tiles.size() ? &tiles[address.slot] : nullptr;
}

bool validWarning(const TileConfig& tile) {
    const WarningLimits limits = storedWarningLimits(tile.parameter);
    return std::isfinite(tile.warning.threshold_native) &&
           std::isfinite(tile.warning.hysteresis_native) &&
           tile.warning.threshold_native >= limits.minimum &&
           tile.warning.threshold_native <= limits.maximum &&
           tile.warning.hysteresis_native >= 0.0f &&
           tile.warning.hysteresis_native <= limits.hysteresis_maximum;
}

bool validDraft(const TileConfig& tile) {
    return static_cast<std::size_t>(tile.parameter) < parameterCount() &&
           validWarning(tile) &&
           tile.decimals <= 5U &&
           static_cast<uint8_t>(tile.flag_active_color) <=
               static_cast<uint8_t>(FlagActiveColor::Red) &&
           static_cast<uint8_t>(tile.warning.direction) <=
               static_cast<uint8_t>(WarningDirection::Below) &&
           tile.warning.delay_ms <= 10000U &&
           std::isfinite(tile.temperature_bar.minimum_native) &&
           std::isfinite(tile.temperature_bar.ready_native) &&
           std::isfinite(tile.temperature_bar.red_native) &&
           std::isfinite(tile.temperature_bar.maximum_native) &&
           tile.temperature_bar.minimum_native >= -999.0f &&
           tile.temperature_bar.minimum_native <
               tile.temperature_bar.ready_native &&
           tile.temperature_bar.ready_native <
               tile.temperature_bar.red_native &&
           tile.temperature_bar.red_native <=
               tile.temperature_bar.maximum_native &&
           tile.temperature_bar.maximum_native <= 999.0f;
}
}  // namespace

bool TileEditorModel::open(TileAddress address, const AppConfig& config) {
    const TileConfig* tile = tileAt(config, address);
    if (tile == nullptr) {
        return false;
    }
    draft_ = {address, *tile};
    open_ = true;
    return true;
}

void TileEditorModel::cancel() {
    open_ = false;
}

bool TileEditorModel::isOpen() const {
    return open_;
}

const TileEditorDraft& TileEditorModel::draft() const {
    return draft_;
}

void TileEditorModel::setParameter(ParameterId parameter) {
    if (open_ && draft_.tile.parameter != parameter) {
        const ParameterKind previous_kind =
            parameterDescriptor(draft_.tile.parameter).kind;
        const ParameterKind next_kind = parameterDescriptor(parameter).kind;
        draft_.tile.parameter = parameter;
        draft_.tile.can_source = 0;
        draft_.tile.decimals=parameterDescriptor(parameter).default_decimals;
        if (previous_kind == ParameterKind::Numeric &&
            next_kind == ParameterKind::Numeric) {
            draft_.tile.warning.enabled = false;
            draft_.tile.temperature_bar =
                defaultTemperatureBarConfig(parameter);
        }
        // Keep a dormant warning inside the new parameter's limits so the
        // draft stays valid (e.g. a 110 C threshold moved to a lambda tile).
        const WarningLimits limits = storedWarningLimits(parameter);
        TileWarningConfig& warning = draft_.tile.warning;
        if (!std::isfinite(warning.threshold_native)) warning.threshold_native = 0.0f;
        if (!std::isfinite(warning.hysteresis_native)) warning.hysteresis_native = 0.0f;
        warning.threshold_native = std::min(std::max(warning.threshold_native,
                                                     limits.minimum), limits.maximum);
        warning.hysteresis_native = std::min(std::max(warning.hysteresis_native, 0.0f),
                                             limits.hysteresis_maximum);
    }
}

void TileEditorModel::setVisible(bool visible) {
    if (open_) {
        draft_.tile.visible = visible;
    }
}

void TileEditorModel::setDecimals(uint8_t decimals) {
    if (open_) {
        draft_.tile.decimals = decimals;
    }
}

void TileEditorModel::setWarning(const TileWarningConfig& warning) {
    if (open_) {
        draft_.tile.warning = warning;
    }
}

void TileEditorModel::setTemperatureBar(
    const TemperatureBarConfig& temperature_bar) {
    if (open_) {
        draft_.tile.temperature_bar = temperature_bar;
    }
}

void TileEditorModel::setFlagActiveColor(FlagActiveColor color) {
    if (open_) {
        draft_.tile.flag_active_color = color;
    }
}

bool TileEditorModel::writeCandidate(AppConfig& config) const {
    TileConfig* destination = tileAt(config, draft_.address);
    if (!open_ || destination == nullptr || !validDraft(draft_.tile)) {
        return false;
    }

    *destination = draft_.tile;
    return true;
}

bool TileEditorModel::applyTo(AppConfig& config) {
    if (!writeCandidate(config)) {
        return false;
    }
    open_ = false;
    return true;
}
