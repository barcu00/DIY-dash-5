#pragma once
#include <cstdint>

// Keep indices stable in NVS and exported JSON. Dark surfaces and brighter
// strokes have separate palettes to keep white labels legible.
struct DisplayTheme {
    uint8_t preset = 0;
    uint8_t background = 0;
    uint8_t panel = 0;
    uint8_t border = 0;
    uint8_t accent = 1;
    static constexpr unsigned custom = 4;
    static constexpr unsigned count = 8;
    static constexpr uint32_t surfaces[count] = {
        0x000203,0x101820,0x11151A,0x07172A,0x14101F,0x081C19,0x201012,0x000000};
    static constexpr uint32_t inks[count] = {
        0x707780,0x00D5F4,0xFFB343,0x72AFFF,0xB994FF,0x55E3A0,0xFF7861,0xE2E9F0};
    static constexpr const char* names[] = {"Classic","Motorsport","OEM","Stealth","Custom"};
    static constexpr const char* dark[] = {"Carbon","Slate","Graphite","Navy","Plum","Pine","Wine","Black"};
    static constexpr const char* bright[] = {"Steel","Cyan","Amber","Blue","Violet","Mint","Coral","Ice"};
    static DisplayTheme make(unsigned id) {
        switch(id) {
            case 1: return {1,7,2,6,2};
            case 2: return {2,3,1,0,3};
            case 3: return {3,7,7,0,7};
            default: return {};
        }
    }
    bool valid() const {
        return preset<=custom && background<count && panel<count && border<count && accent<count;
    }
    void normalize() {
        if (!valid() || preset!=custom) *this=make(preset);
    }
};
