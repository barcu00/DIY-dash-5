#pragma once

#include <cstddef>
#include <cstdint>

// Start screen image on the TF card. The web page scales any picture to
// 800 x 480 and converts it to the panel format (RGB565, little-endian),
// so the dash shows it without an image decoder.
// File: "DDS1", uint16 width, uint16 height (little-endian), then pixels.
namespace SplashImage {
constexpr const char* kPath = "/sdcard/splash.bin";
constexpr const char* kTemporaryPath = "/sdcard/splash.tmp";
constexpr const char* kBackupPath = "/sdcard/splash.bak";
constexpr uint16_t kWidth = 800U;
constexpr uint16_t kHeight = 480U;
constexpr std::size_t kHeaderBytes = 8U;
constexpr std::size_t kPixelBytes = static_cast<std::size_t>(kWidth) * kHeight * 2U;
constexpr std::size_t kFileBytes = kHeaderBytes + kPixelBytes;
constexpr uint32_t kShowMs = 3000U;

inline bool validHeader(const uint8_t* header) {
    return header[0] == 'D' && header[1] == 'D' && header[2] == 'S' && header[3] == '1' &&
           (header[4] | (header[5] << 8)) == kWidth && (header[6] | (header[7] << 8)) == kHeight;
}
}  // namespace SplashImage
