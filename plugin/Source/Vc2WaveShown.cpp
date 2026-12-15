// What the VC-2's PCM OSC shows of its wave: see Vc2WaveShown.h (v704).
#include "Vc2WaveShown.h"
#include "Vc2InputReads.h"
#include <algorithm>
#include <array>

namespace {
// [FW] the wave's words 0x8939cd30 and 0x8939cba0 fill (Vc2WaveStore.cpp): the type +7, the stereo flag's word +0xc,
// the vpsc's frames +0x1c, band 0's data (the data's word 0) +0x30
constexpr int kTypeAt = 7, kStereoAt = 0xc, kFramesAt = 0x1c, kBandAt = 0x30;
// The vpsc types whose band 0 is the audio, measured on every one of the library's samples but its BACKING one
// (VC2_VOCAL_DESIGNER.md, "The wave reader, run"): LITE and SOLO
constexpr std::array<int, 2> kDrawnTypes { 0, 1 };
constexpr uint32_t kSampleBytes = 2;   // a frame's channel, 16 bits
} // namespace

bool vc2WaveTypeDrawn(int type) { return std::ranges::find(kDrawnTypes, type) != kDrawnTypes.end(); }

std::optional<Vc2WaveShown> vc2WaveShown(const Vc2LoadedWaves& w, uint16_t number, uint8_t key, uint8_t velocity) {
    const uint32_t record = w.store.recordOf(vc2WaveKey(number), w);
    if (record == 0) return std::nullopt;
    Vc2WaveShown shown;
    shown.name = vc2RecordName(record, w);
    shown.name.erase(shown.name.find_last_not_of(' ') + 1);
    std::array<uint8_t, kVc2WaveWordsBytes> wave {};
    Vc2WaveSets sets = w.sets;   // the lookups write the sets' buffers
    shown.sample = sets.waveWordsOf(number, wave.data(), key, velocity, w.store, w);
    if (!shown.sample) return shown;
    shown.type = wave[kTypeAt];
    shown.channels = vc2in::u32(wave.data(), kStereoAt) != 0 ? 2 : 1;
    if (!vc2WaveTypeDrawn(shown.type)) return shown;
    const uint32_t from = vc2in::u32(wave.data(), kBandAt);
    shown.frames.resize(static_cast<size_t>(vc2in::u32(wave.data(), kFramesAt)) * (size_t)shown.channels);
    for (size_t i = 0; i < shown.frames.size(); ++i)
        shown.frames[i] = static_cast<int16_t>(w.half(from + kSampleBytes * static_cast<uint32_t>(i)));
    return shown;
}
