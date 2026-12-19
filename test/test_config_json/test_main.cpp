#include <cstring>

#include <unity.h>

// Production changes caught: a tile, layout, unit or logging field lost
// or shifted between JSON and AppConfig (backups would restore the wrong
// bank), and bad values from the web page accepted silently.

#include "net/config_json.h"
#include "ui/dashboard_layout.h"

void test_round_trip_keeps_every_bank_and_setting() {
    static AppConfig config;
    AppConfig::setDefaults(config);
    config.units.pressure = PressureUnit::Psi;
    config.dash_layout = DashboardLayout::AnalogTwin;
    config.can_ack = true;
    config.bus.mode = 1;
    config.bus.priority = 2;
    std::strcpy(config.bus.chassis.data(), "bmw_e90_can");
    config.dash_tiles[0].can_source = 1;
    std::strcpy(config.can.profile_id.data(), "ecumaster_emu_black");
    config.mapping.offset = -256;
    config.mapping.count = 1;
    config.mapping.rules[0] = {0x600, CanIdMapping::Disabled};
    layoutTiles(config, PageId::Track, DashboardLayout::Endurance)[3].parameter = ParameterId::Egt1;
    layoutTiles(config, PageId::Dash, DashboardLayout::OemSport)[1].warning = {true, WarningDirection::Below, 2.5f, 0.2f, 300U};
    LogSettings logging;
    logging.auto_start = true;
    logging.custom_selection = true;
    logging.setSelected(ParameterId::Rpm, true);

    JsonDocument document;
    writeConfigJson(config, logging, document);
    static AppConfig loaded;
    AppConfig::setDefaults(loaded);
    LogSettings loaded_logging;
    char error[64] = "";
    TEST_ASSERT_TRUE(readConfigJson(document.as<JsonVariantConst>(), loaded, loaded_logging, error, sizeof(error)));
    TEST_ASSERT_TRUE(loaded.validate().valid);
    TEST_ASSERT_EQUAL_INT(-256, loaded.mapping.offset);
    TEST_ASSERT_EQUAL_STRING("bmw_e90_can", loaded.bus.chassis.data());
    TEST_ASSERT_EQUAL_UINT8(2, loaded.bus.priority);
    TEST_ASSERT_EQUAL_UINT8(1, loaded.dash_tiles[0].can_source);
    TEST_ASSERT_EQUAL_UINT32(CanIdMapping::Disabled, loaded.mapping.rules[0].target);
    TEST_ASSERT_EQUAL(PressureUnit::Psi, loaded.units.pressure);
    TEST_ASSERT_EQUAL(DashboardLayout::AnalogTwin, loaded.dash_layout);
    TEST_ASSERT_TRUE(loaded.can_ack);
    TEST_ASSERT_EQUAL(ParameterId::Egt1,
        layoutTiles(loaded, PageId::Track, DashboardLayout::Endurance)[3].parameter);
    const TileConfig& warned = layoutTiles(loaded, PageId::Dash, DashboardLayout::OemSport)[1];
    TEST_ASSERT_TRUE(warned.warning.enabled);
    TEST_ASSERT_EQUAL(WarningDirection::Below, warned.warning.direction);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 2.5f, warned.warning.threshold_native);
    TEST_ASSERT_EQUAL_UINT16(300U, warned.warning.delay_ms);
    TEST_ASSERT_TRUE(loaded_logging.auto_start);
    TEST_ASSERT_TRUE(loaded_logging.isSelected(ParameterId::Rpm));
    TEST_ASSERT_EQUAL_UINT32(1U, loaded_logging.selectedCount());
}

void test_partial_document_changes_only_given_fields() {
    static AppConfig config;
    AppConfig::setDefaults(config);
    const uint8_t brightness = config.brightness_percent;
    JsonDocument document;
    deserializeJson(document, "{\"units\":{\"temperature\":1},\"layouts\":{\"track\":7}}");
    LogSettings logging;
    char error[64] = "";
    TEST_ASSERT_TRUE(readConfigJson(document.as<JsonVariantConst>(), config, logging, error, sizeof(error)));
    TEST_ASSERT_EQUAL(TemperatureUnit::Fahrenheit, config.units.temperature);
    TEST_ASSERT_EQUAL(DashboardLayout::Endurance, config.track_layout);
    TEST_ASSERT_EQUAL_UINT8(brightness, config.brightness_percent);
}

void test_rejects_unknown_profile_layout_and_parameter() {
    static AppConfig config;
    LogSettings logging;
    char error[64] = "";
    const char* bad[] = {
        "{\"can\":{\"profile\":\"no_such_ecu\"}}",
        "{\"layouts\":{\"dash\":10}}",
        "{\"banks\":{\"dash\":[[{\"p\":250}]]}}",
    };
    for (const char* text : bad) {
        AppConfig::setDefaults(config);
        JsonDocument document;
        deserializeJson(document, text);
        TEST_ASSERT_FALSE(readConfigJson(document.as<JsonVariantConst>(), config, logging, error, sizeof(error)));
        TEST_ASSERT_TRUE(std::strlen(error) > 0U);
    }
}

void test_schema_11_layout_and_banks_are_migrated() {
    static AppConfig config;
    AppConfig::setDefaults(config);
    JsonDocument document;
    deserializeJson(document,
        "{\"schema\":11,\"layouts\":{\"dash\":6},"
        "\"banks\":{\"dash\":[[],[],[],[],[],[{\"p\":0}],"
        "[{\"p\":23}]]}}"
    );
    LogSettings logging;
    char error[96] = "";

    TEST_ASSERT_TRUE(readConfigJson(document.as<JsonVariantConst>(), config, logging,
                                    error, sizeof(error)));
    TEST_ASSERT_EQUAL(DashboardLayout::OemSport, config.dash_layout);
    TEST_ASSERT_EQUAL(ParameterId::Egt1,
        layoutTiles(config, PageId::Dash, DashboardLayout::OemSport)[0].parameter);
}

void test_future_schema_is_rejected_but_partial_documents_remain_supported() {
    static AppConfig config;
    AppConfig::setDefaults(config);
    LogSettings logging;
    char error[96] = "";
    JsonDocument future;
    future["schema"] = AppConfig::kSchemaVersion + 1U;
    future["brightness"] = 60U;
    TEST_ASSERT_FALSE(readConfigJson(future.as<JsonVariantConst>(), config, logging,
                                     error, sizeof(error)));
    TEST_ASSERT_TRUE(std::strstr(error, "newer") != nullptr);

    JsonDocument partial;
    partial["brightness"] = 60U;
    TEST_ASSERT_TRUE(readConfigJson(partial.as<JsonVariantConst>(), config, logging,
                                    error, sizeof(error)));
    TEST_ASSERT_EQUAL_UINT8(60U, config.brightness_percent);
}

void test_catalog_lists_every_parameter_layout_and_profile() {
    static AppConfig config;
    AppConfig::setDefaults(config);
    JsonDocument document;
    writeCatalogJson(config, document);
    TEST_ASSERT_EQUAL_UINT32(parameterCount(), document["parameters"].size());
    TEST_ASSERT_EQUAL_UINT32(kDashboardLayoutCount, document["layouts"].size());
    TEST_ASSERT_TRUE(document["profiles"].size() > 0U);
    TEST_ASSERT_EQUAL_STRING("FULL GRID", document["layouts"][0]["name"].as<const char*>());
    TEST_ASSERT_TRUE(document["logOrder"].size() > 0U);
    // Visual editor: one rectangle per slot, inside the 800 x 480 screen.
    for (std::size_t i = 0U; i < kDashboardLayoutCount; ++i) {
        JsonArrayConst rects = document["layouts"][i]["rects"].as<JsonArrayConst>();
        TEST_ASSERT_EQUAL_UINT32(document["layouts"][i]["slots"].as<unsigned>(), rects.size());
        for (JsonArrayConst rect : rects) {
            TEST_ASSERT_EQUAL_UINT32(4U, rect.size());
            TEST_ASSERT_TRUE(rect[0].as<int>() >= 0 && rect[0].as<int>() + rect[2].as<int>() <= 800);
            TEST_ASSERT_TRUE(rect[1].as<int>() >= 0 && rect[1].as<int>() + rect[3].as<int>() <= 480);
        }
    }
    TEST_ASSERT_EQUAL_STRING("ODO", document["parameters"][static_cast<unsigned>(ParameterId::Odometer)]["source"].as<const char*>());
    bool found_active_profile = false;
    for (JsonObjectConst profile : document["profiles"].as<JsonArrayConst>()) {
        TEST_ASSERT_TRUE(profile["verification"].is<const char*>());
        TEST_ASSERT_TRUE(profile["transmits"].is<bool>());
        TEST_ASSERT_TRUE(profile["note"].is<const char*>());
        if (profile["transmits"].as<bool>()) found_active_profile = true;
    }
    TEST_ASSERT_TRUE(found_active_profile);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_round_trip_keeps_every_bank_and_setting);
    RUN_TEST(test_partial_document_changes_only_given_fields);
    RUN_TEST(test_rejects_unknown_profile_layout_and_parameter);
    RUN_TEST(test_schema_11_layout_and_banks_are_migrated);
    RUN_TEST(test_future_schema_is_rejected_but_partial_documents_remain_supported);
    RUN_TEST(test_catalog_lists_every_parameter_layout_and_profile);
    return UNITY_END();
}
