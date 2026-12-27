// The metronome's sound (XtMetronomeSound.h, v723)
#include "XtMetronomeSound.h"
#include "XtFwMachine.h"
#include <bit>
#include <cstddef>

namespace {
constexpr uint32_t kAccentAt = 0x897c4a38, kBeatAt = 0x897cca38;   // [FW 0x894dafb2] [FW 0x894daff0] int16 samples
constexpr uint32_t kSetLevel = 0x894da8b0;                         // [FW 0x894a7954]
constexpr uint32_t kGainAt = 0x89cf7ed4;                           // [FW 0x894dac70] the object's +0x28

std::vector<int16_t> romSamples(Sh4& cpu, uint32_t at, int frames) {
    std::vector<int16_t> samples(static_cast<size_t>(frames));
    cpu.read(at, samples.data(), samples.size() * sizeof(int16_t));
    return samples;
}
}

std::shared_ptr<const XtMetronomeSound> XtMetronomeSound::load(const std::string& rom) {
    xtfw::Machine m(rom);
    if (!m.ok || !m.cpu.ptr(kBeatAt, kBeatFrames * sizeof(int16_t))) return nullptr;
    auto made = std::make_shared<XtMetronomeSound>();
    made->accent = romSamples(m.cpu, kAccentAt, kAccentFrames);
    made->beat = romSamples(m.cpu, kBeatAt, kBeatFrames);
    for (uint32_t level = 0; level < made->gains.size(); ++level) {
        if (!m.cpu.call(kSetLevel, { level }, xtfw::kStack)) return nullptr;
        made->gains[level] = std::bit_cast<float>(m.cpu.rd32(kGainAt));
    }
    const bool whole = made->gains.front() <= 0.0f && made->gains.back() >= 1.0f;   // [FW 0x894da8b0] its two ends
    return whole ? made : nullptr;
}
