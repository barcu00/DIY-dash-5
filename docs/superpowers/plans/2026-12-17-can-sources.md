# Chassis and ECU on one CAN interface

1. Exercise source routing, late and missing samples, ID conflicts, rate calculation, schema 14 import and JSON round trips in test_can_profile_fixtures, test_config_repository and test_config_json on GitHub Actions.
2. Extend AppConfig to schema 15. Use the existing TileConfig tail padding for a source byte and clear it for all older layouts. Preserve legacy single-profile IDs and offsets. Keep diagnostic requests exclusive to explicit OBD mode.
3. Build a bounded pair of decoders in src/ecu. Validate effective IDs before saving. Keep independent freshness and export a union profile to the existing parameter picker and logger. Auto prefers chassis speed and RPM, then ECU for other signals. Manual tile selection never falls back.
4. Bind the pair to App, TelemetryManager, CompositeTelemetryView, alarms and tile rendering. Publish a bounded monitor snapshot to the LVGL thread under its lock, and to the HTTP server under its own mutex.
5. Add filtered selectors, status, channels, monitor and saved source choices to UI and Web Config. Confirm conflicts block changes and the existing CAN RX ID editor can resolve them.
6. Run GitHub Actions for both displays, native suites, previews and simulator. Verify published images against the source commit. Vehicle validation remains separate.
