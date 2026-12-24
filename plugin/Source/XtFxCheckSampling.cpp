// xt_fx control's sampler route (v721; HARDWARE_FIRMWARE.md {#sampler}): noise on MAIN and on the input (v722) through
// two units, one of them routed for RESAMPL or for the input.  Words 0 and 1 handed back against the law as this check
// knows it, written apart from XtFxSampling.cpp: MAIN itself, three frames late and its DC taken out (a one-pole, 1/512
// a frame, the chip's as its answer to one sample shows it), by Sampling Type (STEREO, MIX the mean, L, R) at Pre
// Gain's decibels; the input the same, two frames late and at its own level. And what is heard is the unrouted unit's
// to the bit, MAIN and DIR alike (d-43).  XT_FX_MAIN only.
#ifdef XT_FX_MAIN
#include "XtFxCheckUnit.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace xtfxcheck {
namespace {
constexpr int kFrames = 4096, kLead = 8820;   // compared; and played before it, 200 ms, for the routing's fades
constexpr int kMainWords = 2;
constexpr int kDirFirst = 6;                  // the frame's DIR L
constexpr double kTableStep = 0.002;          // the gains are 16-bit words, near their decibels
constexpr double kLastBits = 98304.0;         // 1.5 of the sample's 16 bits: the DC's truncation leaves near one

constexpr int kLate = 3, kInputLate = 2;      // frames from MAIN, and from the input, to the words
constexpr double kDcStep = 1.0 / 512.0;

double sampledLaw(int type, const std::array<double, kMainWords>& main, int side) {
    const auto [left, right] = main;
    const double mix = (left + right) / 2.0;
    const std::array<std::array<double, kMainWords>, 4> laws {
        { { left, right }, { mix, mix }, { left, left }, { right, right } }
    };
    return laws[static_cast<size_t>(type)][static_cast<size_t>(side)];
}

struct SamplerOff {
    int words = 0, heard = 0;
};
SamplerOff samplerOff(const char* rom, const XtFxSampling& asked, uint32_t seed) {
    const auto [type, gain, input, none] = asked;
    const auto routed = settledUnit(rom, xtVSynthFx(), {}), plain = settledUnit(rom, xtVSynthFx(), {});
    routed->control().sample(asked);
    routed->control().update();
    const double by = std::pow(10.0, gain / 20.0);
    const float quiet = static_cast<float>(1.0 / std::max(1.0, by));   // noise no gain takes to the word's end
    Rng r(seed);
    std::array<std::array<double, kMainWords>, kLate> late {};   // what the chip has still to hand back, oldest first
    std::array<double, kMainWords> dc {};
    SamplerOff off;
    for (int i = 0; i < kLead + kFrames; ++i) {
        float frame[8] = {}, a[2], b[2];
        // MAIN and DIR in the plugin's units, sixteen times the XT's bus
        for (int w = 0; w < kMainWords; ++w) {
            frame[w] = static_cast<float>(static_cast<int32_t>(r.next())) * quiet;
            frame[kDirFirst + w] = static_cast<float>(static_cast<int32_t>(r.next()));
        }
        const float inputQuiet = quiet / 2.0f;   // STEREO's DC taken out can pass the noise's own end
        const auto inputWord = [&] {
            const auto noise = static_cast<float>(static_cast<int32_t>(r.next()));
            return static_cast<int32_t>(noise * inputQuiet);
        };
        const std::array<int32_t, kMainWords> in { inputWord(), inputWord() };
        routed->pushInput(in.data(), 1);
        plain->pushInput(in.data(), 1);
        routed->process(frame, a, 1);
        plain->process(frame, b, 1);
        off.heard += a[0] != b[0] || a[1] != b[1] || routed->returned()[0] != plain->returned()[0] ||
                     routed->returned()[1] != plain->returned()[1];   // and what the EXT IN OSCs are handed
        for (int side = 0; side < kMainWords; ++side) {
            double& mean = dc[static_cast<size_t>(side)];
            const double moved = sampledLaw(type, late[0], side) - mean;
            mean += moved * kDcStep;
            const double want = moved * by;
            const double have = routed->sampled()[side];
            const double most = std::abs(want) * kTableStep + kLastBits;
            off.words += i >= kLead && std::abs(have - want) > most;
        }
        std::rotate(late.begin(), late.begin() + 1, late.end());
        auto& next = late[static_cast<size_t>((input ? kInputLate : kLate) - 1)];
        for (size_t w = 0; w < dc.size(); ++w) next[w] = input ? in[w] : static_cast<double>(frame[w]) / 16.0;
    }
    return off;
}
} // namespace

void samplerThroughUnit(const char* rom, uint32_t seed) {
    int tried = 0, different = 0;
    static constexpr int kGains[] = { -12, 0, 7, 24, 25, 36 };   // [FW 0x894af030] its two stages change over at 25
    for (int way = 0; way < 8; ++way)
        for (const int gain : kGains) {
            const XtFxSampling asked { way % 4, gain, way >= 4 };
            const SamplerOff off = samplerOff(rom, asked, seed + static_cast<uint32_t>(tried));
            tried += 2;
            different += (off.words != 0) + (off.heard != 0);
            if ((off.words || off.heard) && xtSwitch("XT_FX_FIRST"))
                std::printf("  sampler: %s, Type %d, Pre Gain %d: %d words off the law, %d frames heard otherwise\n",
                            asked.input ? "INPUT" : "RESAMPL", asked.type, gain, off.words, off.heard);
        }
    std::printf("the sampler's words through the unit: %d samples, %d different\n", tried, different);
}
} // namespace xtfxcheck
#endif
