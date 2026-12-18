#include "net/config_json.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#if defined(ESP_PLATFORM)
#include <esp_heap_caps.h>
#endif

#include "ecu/can_profile_registry.h"
#include "ecu/can_pair.h"
#include "ecu/parameter_capabilities.h"
#include "logging/large_alloc.h"
#include "logging/log_parameters.h"
#include "telemetry/parameter_registry.h"
#include "ui/dashboard_layout.h"
#include "ui/tile_engine.h"

void* LargeAllocator::allocate(std::size_t size) { return allocateLarge(size); }
void LargeAllocator::deallocate(void* pointer) { releaseLarge(pointer); }
void* LargeAllocator::reallocate(void* pointer, std::size_t new_size) {
#if defined(ESP_PLATFORM)
    void* moved = heap_caps_realloc(pointer, new_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (moved != nullptr) return moved;
#endif
    return std::realloc(pointer, new_size);
}
LargeAllocator* LargeAllocator::instance() {
    static LargeAllocator allocator;
    return &allocator;
}

namespace {
const char* pageKey(PageId page) { return page == PageId::Dash ? "dash" : "track"; }

constexpr uint32_t kFirstSchemaWithRemovedModernLayout = 8U;
constexpr uint32_t kLastSchemaWithRemovedModernLayout = 11U;
constexpr unsigned kRemovedModernLayout = 5U;

bool usesLegacyLayoutOrder(uint32_t schema) {
    return schema >= kFirstSchemaWithRemovedModernLayout &&
           schema <= kLastSchemaWithRemovedModernLayout;
}

bool migrateLayoutIndex(unsigned stored, PageId page, bool legacy,
                        DashboardLayout& layout) {
    if (legacy && stored == kRemovedModernLayout) {
        layout = page == PageId::Track ? DashboardLayout::ClassicTrack
                                       : DashboardLayout::ClassicDash;
        return true;
    }
    if (legacy && stored > kRemovedModernLayout) --stored;
    if (stored >= kDashboardLayoutCount) return false;
    layout = static_cast<DashboardLayout>(stored);
    return true;
}

void writeTile(const TileConfig& tile, JsonObject out) {
    out["p"] = static_cast<unsigned>(tile.parameter);
    out["src"] = tile.can_source;
    out["v"] = tile.visible;
    out["d"] = tile.decimals;
    JsonObject warning = out["w"].to<JsonObject>();
    warning["on"] = tile.warning.enabled;
    warning["below"] = tile.warning.direction == WarningDirection::Below;
    warning["th"] = tile.warning.threshold_native;
    warning["hy"] = tile.warning.hysteresis_native;
    warning["delay"] = tile.warning.delay_ms;
    JsonObject bar = out["bar"].to<JsonObject>();
    bar["on"] = tile.temperature_bar.enabled;
    bar["min"] = tile.temperature_bar.minimum_native;
    bar["ready"] = tile.temperature_bar.ready_native;
    bar["red"] = tile.temperature_bar.red_native;
    bar["max"] = tile.temperature_bar.maximum_native;
    out["flag"] = static_cast<unsigned>(tile.flag_active_color);
}

bool fail(char* error, std::size_t capacity, const char* message) {
    if (error != nullptr && capacity > 0U) std::snprintf(error, capacity, "%s", message);
    return false;
}

template <typename T>
void readNumber(JsonVariantConst value, T& target) {
    if (value.is<float>() || value.is<long>()) target = value.as<T>();
}

void readBool(JsonVariantConst value, bool& target) {
    if (value.is<bool>()) target = value.as<bool>();
}

bool readTile(JsonVariantConst in, TileConfig& tile, char* error, std::size_t capacity) {
    if (!in.is<JsonObjectConst>()) return true;
    if (in["p"].is<unsigned>()) {
        const unsigned parameter = in["p"].as<unsigned>();
        if (parameter >= parameterCount()) return fail(error, capacity, "Unknown parameter in a tile");
        tile.parameter = static_cast<ParameterId>(parameter);
    }
    if (!in["src"].isNull()) {
        if (!in["src"].is<unsigned>() || in["src"].as<unsigned>() > 2)
            return fail(error, capacity, "Invalid tile source");
        tile.can_source = in["src"].as<uint8_t>();
    }
    readBool(in["v"], tile.visible);
    if (in["d"].is<unsigned>()) tile.decimals = static_cast<uint8_t>(in["d"].as<unsigned>() > 3U ? 3U : in["d"].as<unsigned>());
    JsonVariantConst warning = in["w"];
    if (warning.is<JsonObjectConst>()) {
        readBool(warning["on"], tile.warning.enabled);
        if (warning["below"].is<bool>())
            tile.warning.direction = warning["below"].as<bool>() ? WarningDirection::Below : WarningDirection::Above;
        readNumber(warning["th"], tile.warning.threshold_native);
        readNumber(warning["hy"], tile.warning.hysteresis_native);
        readNumber(warning["delay"], tile.warning.delay_ms);
    }
    JsonVariantConst bar = in["bar"];
    if (bar.is<JsonObjectConst>()) {
        readBool(bar["on"], tile.temperature_bar.enabled);
        readNumber(bar["min"], tile.temperature_bar.minimum_native);
        readNumber(bar["ready"], tile.temperature_bar.ready_native);
        readNumber(bar["red"], tile.temperature_bar.red_native);
        readNumber(bar["max"], tile.temperature_bar.maximum_native);
    }
    if (in["flag"].is<unsigned>() && in["flag"].as<unsigned>() <= 2U)
        tile.flag_active_color = static_cast<FlagActiveColor>(in["flag"].as<unsigned>());
    return true;
}
}  // namespace

void writeConfigJson(const AppConfig& config, const LogSettings& logging, JsonDocument& document) {
    document.clear();
    auto theme = document["theme"].to<JsonObject>();
    theme["preset"] = config.theme.preset;
    theme["background"] = config.theme.background;
    theme["panel"] = config.theme.panel;
    theme["border"] = config.theme.border;
    theme["accent"] = config.theme.accent;
    auto rgb=theme["rgb"].to<JsonArray>();
    for(unsigned i=0;i<4;i++) rgb.add(config.theme.color(i));
    document["schema"] = config.schema_version;
    document["source"] = config.data_source == DataSource::Can ? "can" : "demo";
    document["brightness"] = config.brightness_percent;
    document["warningSound"] = config.warning_sound_enabled;
    document["trendWindow"] = config.trend_window_s;
    document["rpmScaleMax"] = config.rpm_scale_max;
    document["racechrono"] = config.racechrono.enabled;
    JsonObject can = document["can"].to<JsonObject>();
    can["profile"] = config.can.profile_id.data();
    can["bitrate"] = config.can.bitrate;
    can["timeout"] = config.can.timeout_ms;
    can["ack"] = config.can_ack;
    can["mode"] = config.bus.mode;
    can["chassis"] = config.bus.chassis.data();
    can["priority"] = config.bus.priority;
    can["offset"] = config.mapping.offset;
    JsonArray rules = can["rules"].to<JsonArray>();
    for (unsigned i = 0; i < config.mapping.count && i < CanIdMapping::Capacity; ++i) {
        JsonObject rule = rules.add<JsonObject>();
        rule["source"] = config.mapping.rules[i].source;
        rule["target"] = config.mapping.rules[i].target;
    }
    JsonObject shift = document["shift"].to<JsonObject>();
    shift["start"] = config.shift.start_rpm;
    shift["red"] = config.shift.red_rpm;
    shift["flash"] = config.shift.flash_rpm;
    shift["max"] = config.shift.max_rpm;
    shift["flashEnabled"] = config.shift.flash_enabled;
    JsonObject units = document["units"].to<JsonObject>();
    units["temperature"] = static_cast<unsigned>(config.units.temperature);
    units["pressure"] = static_cast<unsigned>(config.units.pressure);
    units["speed"] = static_cast<unsigned>(config.units.speed);
    units["mixture"] = static_cast<unsigned>(config.units.mixture);
    units["stoich"] = config.units.stoich_afr;
    JsonObject layouts = document["layouts"].to<JsonObject>();
    layouts["dash"] = static_cast<unsigned>(config.dash_layout);
    layouts["track"] = static_cast<unsigned>(config.track_layout);
    JsonObject banks = document["banks"].to<JsonObject>();
    for (const PageId page : {PageId::Dash, PageId::Track}) {
        JsonArray page_banks = banks[pageKey(page)].to<JsonArray>();
        for (std::size_t layout = 0U; layout < kDashboardLayoutCount; ++layout) {
            JsonArray tiles = page_banks.add<JsonArray>();
            for (const TileConfig& tile : layoutTiles(config, page, static_cast<DashboardLayout>(layout)))
                writeTile(tile, tiles.add<JsonObject>());
        }
    }
    JsonObject log = document["logging"].to<JsonObject>();
    log["autoStart"] = logging.auto_start;
    log["combine"] = unsigned(logging.combine);
    log["secondTrigger"] = unsigned(logging.second_trigger);
    log["secondBelow"] = logging.second_comparator == LogComparator::Below;
    log["secondThreshold"] = logging.second_threshold;
    log["trigger"] = static_cast<unsigned>(logging.trigger);
    log["below"] = logging.comparator == LogComparator::Below;
    log["threshold"] = logging.threshold_native;
    log["stopDelay"] = logging.stop_delay_s;
    log["custom"] = logging.custom_selection;
    JsonArray selected = log["selected"].to<JsonArray>();
    for (std::size_t i = 0U; i < parameterCount(); ++i)
        if (logging.isSelected(static_cast<ParameterId>(i))) selected.add(static_cast<unsigned>(i));
}

bool readConfigJson(JsonVariantConst source, AppConfig& config, LogSettings& logging,
                    char* error, std::size_t capacity) {
    if (!source.is<JsonObjectConst>()) return fail(error, capacity, "Expected a JSON object");
    uint32_t schema = AppConfig::kSchemaVersion;
    if (source["schema"].is<unsigned>()) {
        schema = source["schema"].as<uint32_t>();
        if (schema > AppConfig::kSchemaVersion)
            return fail(error, capacity, "Settings were created by newer firmware");
    }
    const bool legacy_layout_order = usesLegacyLayoutOrder(schema);
    if (source["source"].is<const char*>())
        config.data_source = std::strcmp(source["source"].as<const char*>(), "can") == 0
                                 ? DataSource::Can : DataSource::Demo;
    if (!source["theme"].isNull()) {
        auto theme = source["theme"];
        for (auto key : {"preset","background","panel","border","accent"})
            if (!theme[key].is<uint8_t>()) return fail(error, capacity, "Invalid theme");
        config.theme = {theme["preset"].as<uint8_t>(), theme["background"].as<uint8_t>(),
            theme["panel"].as<uint8_t>(), theme["border"].as<uint8_t>(), theme["accent"].as<uint8_t>()};
        if (!theme["rgb"].isNull()) {
            auto colors=theme["rgb"].as<JsonArrayConst>();
            if(colors.size()!=4) return fail(error,capacity,"Expected four RGB values");
            for(unsigned i=0;i<4;i++) {
                if(!colors[i].is<uint32_t>() || colors[i].as<uint32_t>()>0xffffffU)
                    return fail(error,capacity,"Invalid RGB value");
                config.theme.rgb[i]=colors[i].as<uint32_t>();
            }
        }
        if (!config.theme.valid()) return fail(error, capacity, "Invalid theme color");
        config.theme.normalize();
    } else if (schema < 16) config.theme = {};
    readNumber(source["brightness"], config.brightness_percent);
    readBool(source["warningSound"], config.warning_sound_enabled);
    readNumber(source["trendWindow"], config.trend_window_s);
    readNumber(source["rpmScaleMax"], config.rpm_scale_max);
    readBool(source["racechrono"], config.racechrono.enabled);
    if (schema < 15) {
        config.bus = {};
        config.resetTileSources();
    }
    JsonVariantConst can = source["can"];
    if (can.is<JsonObjectConst>()) {
        if (can["profile"].is<const char*>()) {
            const char* id = can["profile"].as<const char*>();
            // "custom" may be defined in the same document (customProfile).
            if (std::strcmp(id, "none") != 0 && std::strcmp(id, CustomCanProfile::kId) != 0 &&
                CanProfileRegistry::find(id) == nullptr)
                return fail(error, capacity, "Unknown CAN profile");
            if (std::strcmp(config.can.profile_id.data(), id) != 0 || schema < 14U)
                config.mapping = {};
            config.can.profile_id.fill('\0');
            std::strncpy(config.can.profile_id.data(), id, config.can.profile_id.size() - 1U);
        }
        if (!can["mode"].isNull()) {
            if (!can["mode"].is<unsigned>() || can["mode"].as<unsigned>() > 4)
                return fail(error, capacity, "Invalid connection");
            config.bus.mode = can["mode"].as<uint8_t>();
        }
        if (!can["priority"].isNull()) {
            if (!can["priority"].is<unsigned>() || can["priority"].as<unsigned>() > 2)
                return fail(error, capacity, "Invalid priority");
            config.bus.priority = can["priority"].as<uint8_t>();
        }
        if (!can["chassis"].isNull()) {
            const char* id = can["chassis"].as<const char*>();
            if (!id || std::strlen(id) >= config.bus.chassis.size())
                return fail(error, capacity, "Invalid chassis");
            std::strcpy(config.bus.chassis.data(),id);
        }
        readNumber(can["bitrate"], config.can.bitrate);
        readNumber(can["timeout"], config.can.timeout_ms);
        readBool(can["ack"], config.can_ack);
        if (!can["offset"].isNull()) {
            if (!can["offset"].is<int32_t>()) return fail(error, capacity, "Invalid CAN offset");
            config.mapping.offset = can["offset"].as<int32_t>();
        }
        if (!can["rules"].isNull()) {
            if (!can["rules"].is<JsonArrayConst>() || can["rules"].size() > CanIdMapping::Capacity)
                return fail(error, capacity, "Expected up to 16 CAN rules");
            config.mapping.count = 0;
            for (JsonVariantConst r : can["rules"].as<JsonArrayConst>()) {
                if (!r["source"].is<uint32_t>() || !r["target"].is<uint32_t>())
                    return fail(error, capacity, "Invalid CAN rule");
                config.mapping.rules[config.mapping.count++] =
                    {r["source"].as<uint32_t>(), r["target"].as<uint32_t>()};
            }
        }
        const auto* profile = CanProfileRegistry::find(config.can.profile_id.data());
        if (!config.mapping.valid(profile == CanProfileRegistry::custom() ? nullptr : profile))
            return fail(error, capacity, "Invalid CAN mapping: check profile, range and duplicate IDs");
    }
    if (std::strcmp(config.can.profile_id.data(), "custom") != 0)
        if (const char* why = busError(config)) return fail(error, capacity, why);
    JsonVariantConst shift = source["shift"];
    if (shift.is<JsonObjectConst>()) {
        readNumber(shift["start"], config.shift.start_rpm);
        readNumber(shift["red"], config.shift.red_rpm);
        readNumber(shift["flash"], config.shift.flash_rpm);
        readNumber(shift["max"], config.shift.max_rpm);
        readBool(shift["flashEnabled"], config.shift.flash_enabled);
    }
    JsonVariantConst units = source["units"];
    if (units.is<JsonObjectConst>()) {
        if (units["temperature"].is<unsigned>() && units["temperature"].as<unsigned>() <= 1U)
            config.units.temperature = static_cast<TemperatureUnit>(units["temperature"].as<unsigned>());
        if (units["pressure"].is<unsigned>() && units["pressure"].as<unsigned>() <= 2U)
            config.units.pressure = static_cast<PressureUnit>(units["pressure"].as<unsigned>());
        if (units["speed"].is<unsigned>() && units["speed"].as<unsigned>() <= 1U)
            config.units.speed = static_cast<SpeedUnit>(units["speed"].as<unsigned>());
        if (units["mixture"].is<unsigned>() && units["mixture"].as<unsigned>() <= 1U)
            config.units.mixture = static_cast<MixtureUnit>(units["mixture"].as<unsigned>());
        readNumber(units["stoich"], config.units.stoich_afr);
    }
    JsonVariantConst layouts = source["layouts"];
    if (layouts.is<JsonObjectConst>()) {
        for (const PageId page : {PageId::Dash, PageId::Track}) {
            JsonVariantConst value = layouts[pageKey(page)];
            if (!value.is<unsigned>()) continue;
            DashboardLayout migrated{};
            if (!migrateLayoutIndex(value.as<unsigned>(), page, legacy_layout_order, migrated))
                return fail(error, capacity, "Unknown layout");
            (page == PageId::Dash ? config.dash_layout : config.track_layout) = migrated;
        }
    }
    JsonVariantConst banks = source["banks"];
    if (banks.is<JsonObjectConst>()) {
        for (const PageId page : {PageId::Dash, PageId::Track}) {
            JsonArrayConst page_banks = banks[pageKey(page)].as<JsonArrayConst>();
            std::size_t stored_layout = 0U;
            for (JsonVariantConst tiles : page_banks) {
                const std::size_t source_layout = stored_layout++;
                if (legacy_layout_order && source_layout == kRemovedModernLayout) continue;
                const std::size_t layout = legacy_layout_order && source_layout > kRemovedModernLayout
                                               ? source_layout - 1U : source_layout;
                if (layout >= kDashboardLayoutCount) break;
                auto bank = layoutTiles(config, page, static_cast<DashboardLayout>(layout));
                std::size_t slot = 0U;
                for (JsonVariantConst tile : tiles.as<JsonArrayConst>()) {
                    if (slot >= bank.size()) break;
                    if (!readTile(tile, bank[slot++], error, capacity)) return false;
                }
            }
        }
    }
    JsonVariantConst log = source["logging"];
    if (log.is<JsonObjectConst>()) {
        if (schema < 16) logging.combine = LogSettings::Combine::Single;
        if (!log["combine"].isNull()) {
            if (!log["combine"].is<unsigned>() || log["combine"].as<unsigned>() > 2 ||
                !log["secondTrigger"].is<unsigned>() || log["secondTrigger"].as<unsigned>() >= parameterCount() ||
                !log["secondBelow"].is<bool>() || !log["secondThreshold"].is<float>())
                return fail(error, capacity, "Invalid second logging condition");
            logging.combine = LogSettings::Combine(log["combine"].as<unsigned>());
            logging.second_trigger = ParameterId(log["secondTrigger"].as<unsigned>());
            logging.second_comparator = log["secondBelow"].as<bool>() ? LogComparator::Below : LogComparator::Above;
            logging.second_threshold = log["secondThreshold"].as<float>();
        }
        readBool(log["autoStart"], logging.auto_start);
        if (log["trigger"].is<unsigned>() && log["trigger"].as<unsigned>() < parameterCount())
            logging.trigger = static_cast<ParameterId>(log["trigger"].as<unsigned>());
        if (log["below"].is<bool>())
            logging.comparator = log["below"].as<bool>() ? LogComparator::Below : LogComparator::Above;
        readNumber(log["threshold"], logging.threshold_native);
        readNumber(log["stopDelay"], logging.stop_delay_s);
        readBool(log["custom"], logging.custom_selection);
        if (log["selected"].is<JsonArrayConst>()) {
            logging.selected.fill(0U);
            for (JsonVariantConst id : log["selected"].as<JsonArrayConst>())
                if (id.is<unsigned>() && id.as<unsigned>() < parameterCount())
                    logging.setSelected(static_cast<ParameterId>(id.as<unsigned>()), true);
        }
        if (!logging.normalize()) return fail(error, capacity, "Invalid logging settings");
    }
    return true;
}

void writeCatalogJson(const AppConfig& config, JsonDocument& document) {
    document.clear();
    auto presets = document["themes"].to<JsonArray>();
    for(unsigned i=0;i<=DisplayTheme::custom;i++) {
        const auto t=DisplayTheme::make(i);
        auto p=presets.add<JsonArray>();
        p.add(DisplayTheme::names[i]); p.add(t.background); p.add(t.panel); p.add(t.border); p.add(t.accent);
    }
    auto palette = document["palette"].to<JsonArray>();
    for(unsigned i=0;i<DisplayTheme::count;i++) {
        auto row=palette.add<JsonArray>();
        row.add(DisplayTheme::dark[i]); row.add(DisplayTheme::surfaces[i]);
        row.add(DisplayTheme::bright[i]); row.add(DisplayTheme::inks[i]);
    }
    auto* pair = createLarge<CanPair>();
    if (pair) pair->configure(config);
    const CanProfile* profile = pair ? pair->profile() : nullptr;
    const ParameterCapabilities capabilities =
        ParameterCapabilities::forSource(config.data_source, profile);
    const LogParameterList loggable =
        LogParameterList::build(config.data_source, profile, config.racechrono.enabled);
    destroyLarge(pair);
    JsonArray parameters = document["parameters"].to<JsonArray>();
    for (std::size_t i = 0U; i < parameterCount(); ++i) {
        const ParameterDescriptor& descriptor = parameterDescriptor(static_cast<ParameterId>(i));
        JsonObject item = parameters.add<JsonObject>();
        item["id"] = static_cast<unsigned>(i);
        item["name"] = descriptor.name;
        item["short"] = descriptor.short_name;
        item["unit"] = static_cast<unsigned>(descriptor.native_unit);
        item["flag"] = descriptor.kind == ParameterKind::Flag;
        item["supported"] = capabilities.supports(static_cast<ParameterId>(i));
        // Where a log column would come from now: CAN/DEMO, RC, ODO or N/A.
        item["source"] = loggable.tagOf(static_cast<ParameterId>(i));
    }
    JsonArray order = document["logOrder"].to<JsonArray>();
    for (std::size_t i = 0U; i < loggable.count(); ++i)
        order.add(static_cast<unsigned>(loggable.at(i)));
    // Layout drawings for the visual editor: every slot's rectangle on the
    // 800 x 480 screen (all tiles shown), plus the RPM bar or dial.
    AppConfig* probe = createLarge<AppConfig>(config);
    JsonArray layouts = document["layouts"].to<JsonArray>();
    for (std::size_t i = 0U; i < kDashboardLayoutCount; ++i) {
        const auto layout = static_cast<DashboardLayout>(i);
        JsonObject item = layouts.add<JsonObject>();
        item["name"] = dashboardLayoutName(layout);
        item["slots"] = dashboardLayoutSlotCount(layout);
        item["tachBar"] = layoutHasTachBar(layout);
        item["dial"] = layoutIsDial(layout);
        if (probe == nullptr) continue;
        probe->dash_layout = layout;
        for (TileConfig& tile : layoutTiles(*probe, PageId::Dash, layout)) tile.visible = true;
        const TilePlacementList placements = TileEngine::placements(PageId::Dash, *probe);
        JsonArray rects = item["rects"].to<JsonArray>();
        for (std::size_t slot = 0U; slot < dashboardLayoutSlotCount(layout); ++slot) {
            JsonArray rect = rects.add<JsonArray>();
            for (std::size_t p = 0U; p < placements.count; ++p) {
                if (placements.items[p].address.slot != slot) continue;
                const TileGeometry& g = placements.items[p].geometry;
                rect.add(g.x);
                rect.add(g.y);
                rect.add(g.width);
                rect.add(g.height);
            }
        }
    }
    destroyLarge(probe);
    JsonArray profiles = document["profiles"].to<JsonArray>();
    for (std::size_t i = 0U; i < CanProfileRegistry::count(); ++i) {
        const CanProfile* item = CanProfileRegistry::at(i);
        if (item == nullptr) continue;
        JsonObject entry = profiles.add<JsonObject>();
        entry["id"] = item->id;
        entry["name"] = item->name;
        entry["bitrate"] = item->default_bitrate;
        entry["verification"] = item->verification == CanProfileVerification::Verified
                                      ? "verified" : "experimental";
        entry["transmits"] = item->uds != nullptr;
        entry["chassis"] = chassisProfile(item);
        auto caps = ParameterCapabilities::forSource(DataSource::Can,item);
        auto idsAvailable = entry["channels"].to<JsonArray>();
        for (size_t j=0; j<caps.count(); ++j) idsAvailable.add(unsigned(caps.at(j)));
        if (!item->uds && item != CanProfileRegistry::custom()) {
            entry["base"] = item->base_id;
            JsonArray ids = entry["frames"].to<JsonArray>();
            for (size_t j = 0; j < item->frame_count; ++j)
                ids.add(CanIdMapping::key(item->frames[j]));
        }
        entry["protocol"] = item->protocol_version != nullptr ? item->protocol_version : "";
        entry["note"] = item->provenance_note != nullptr ? item->provenance_note : "";
    }
}

void writeCustomProfileJson(const CustomCanProfile& profile, JsonObject out) {
    out["name"] = profile.name.data();
    out["bitrate"] = profile.bitrate;
    JsonArray signals = out["signals"].to<JsonArray>();
    for (std::size_t i = 0U; i < profile.signal_count; ++i) {
        const CustomSignal& s = profile.signals[i];
        const CustomFrame& f = profile.frames[s.frame];
        JsonObject item = signals.add<JsonObject>();
        item["id"] = f.id;
        item["ext"] = f.extended;
        item["dlc"] = f.dlc;
        item["p"] = s.parameter;
        item["byte"] = s.byte_offset;
        item["type"] = static_cast<unsigned>(s.raw_type);
        item["big"] = s.byte_order == ByteOrder::Big;
        item["flag"] = s.kind == CustomSignalKind::Flag;
        item["bit"] = s.bit;
        item["inv"] = s.inverted;
        item["timeout"] = s.timeout_ms;
        item["scale"] = s.scale;
        item["offset"] = s.offset;
        item["min"] = s.minimum;
        item["max"] = s.maximum;
    }
}

bool readCustomProfileJson(JsonVariantConst source, CustomCanProfile& profile, char* error,
                           std::size_t capacity) {
    if (!source.is<JsonObjectConst>()) return fail(error, capacity, "Expected a profile object");
    CustomCanProfile result{};
    if (source["name"].is<const char*>())
        std::snprintf(result.name.data(), result.name.size(), "%s", source["name"].as<const char*>());
    readNumber(source["bitrate"], result.bitrate);
    for (JsonVariantConst item : source["signals"].as<JsonArrayConst>()) {
        if (result.signal_count >= CustomCanProfile::kMaxSignals)
            return fail(error, capacity, "More than 48 signals");
        uint32_t id = 0U;
        bool extended = false;
        unsigned dlc = 8U;
        readNumber(item["id"], id);
        readBool(item["ext"], extended);
        readNumber(item["dlc"], dlc);
        const int frame = customFrameIndex(result, id, extended, static_cast<uint8_t>(dlc));
        if (frame < 0) return fail(error, capacity, "More than 16 frames");
        CustomSignal s{};
        s.frame = static_cast<uint8_t>(frame);
        readNumber(item["p"], s.parameter);
        readNumber(item["byte"], s.byte_offset);
        unsigned type = 0U;
        readNumber(item["type"], type);
        if (type > static_cast<unsigned>(RawType::Signed32)) return fail(error, capacity, "Unknown value type");
        s.raw_type = static_cast<RawType>(type);
        bool big = false, flag = false;
        readBool(item["big"], big);
        readBool(item["flag"], flag);
        s.byte_order = big ? ByteOrder::Big : ByteOrder::Little;
        s.kind = flag ? CustomSignalKind::Flag : CustomSignalKind::Value;
        readNumber(item["bit"], s.bit);
        readBool(item["inv"], s.inverted);
        readNumber(item["timeout"], s.timeout_ms);
        readNumber(item["scale"], s.scale);
        readNumber(item["offset"], s.offset);
        readNumber(item["min"], s.minimum);
        readNumber(item["max"], s.maximum);
        result.signals[result.signal_count++] = s;
    }
    if (!validateCustomProfile(result, error, capacity)) return false;
    profile = result;
    return true;
}
