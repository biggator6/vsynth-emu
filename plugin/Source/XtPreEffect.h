#pragma once
// The sampler's pre-effect (v724; HARDWARE_FIRMWARE.md {#sampler-pre-effects}): its settings as the parameters 0x4fe to
// 0x509 read, in their order, and the bytes rom.2's set-up hands its driver for them.  Type 0 OFF, 1 COMP+NS, 2 LMT+NS,
// 3 NS; then Compressor Sustain, Attack, Tone, Level; Limiter Ratio, Threshold, Release, Tone, Level; Noise Suppressor
// Threshold, Release.
#include <array>
#include <cstddef>
#include <cstdint>

using XtPreEffect = std::array<int8_t, 12>;
inline constexpr size_t kXtPreEffectValues = 11;   // all but Type

// [FW 0x894a76c4] The driver takes Attack before Sustain, and Ratio after Release
constexpr std::array<uint8_t, kXtPreEffectValues> xtPreEffectBytes(const XtPreEffect& p) {
    constexpr std::array<uint8_t, kXtPreEffectValues> kPlaces { 2, 1, 3, 4, 6, 7, 5, 8, 9, 10, 11 };
    std::array<uint8_t, kXtPreEffectValues> bytes {};
    for (size_t i = 0; i < bytes.size(); ++i) bytes[i] = static_cast<uint8_t>(p[kPlaces[i]]);
    return bytes;
}
