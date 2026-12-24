// VSynthEmuVc2PlayTest's checks of a session's own waves in the plugin's part (v810; HARDWARE_FIRMWARE.md
// {#vc2-session-waves}), on rom.4's default patch with OSC 1 on PCM at a Wave Number.  A factory wave copied to another
// number plays there as at its own, bit for bit, by a part made on the session's load; a wave of the user's imported to
// an empty number is heard there, where nothing was, at its own pitch and an octave below, with the OSC's Loop Sw on,
// and with it and Vari Sw off is silent, as rom.4's plain player leaves it; and the factory's back, the part plays from
// the process's again.
#include "TestPatches.h"
#include "TestWave.h"
#include "Vc2PlayRig.h"
#include "Vc2WavesRig.h"
#include <numbers>

namespace {
constexpr double kRate = 44100.0;
constexpr int kKey = 60, kUp = 72;
constexpr int kVocoder = 0x193, kTva = 0x2d9;   // [FW] the Vocoder and TVA Switches
constexpr int kOscOn = 0x2e4, kOscType = 0x2e5, kWaveNumber = 0x2fe, kPcm = 1;   // [FW] OSC 1's
constexpr int kLoop = 0x313;       // [FW] its Loop Sw; its Vari Sw stays off, the default patch's
constexpr double kNear = 0.05;     // the note's start and the crossings' count
constexpr int kFactoryWave = 1, kCopied = 100, kMine = 59;                       // 59 the first past the factory's

juce::File patchOn(TestChecks& check, const juce::File& work, int wave, bool loop = false) {
    return vc2PlayPatch(check, work, "wave" + juce::String(wave) + (loop ? "loop" : ""),
                        { { kVocoder, 0 }, { kTva, 1 }, { kOscOn, 1 }, { kOscType, kPcm }, { kWaveNumber, wave },
                          { kLoop, loop ? 1 : 0 } });
}

void copyPlays(TestChecks& check, const juce::File& work) {
    const auto factory = vc2Processor(check, patchOn(check, work, kFactoryWave), kRate);
    const auto copied = vc2Processor(check, patchOn(check, work, kCopied), kRate);
    std::string why;
    const int made = copied->vc2Play().built();
    check(ownWavesOf(*copied).change([](Vc2WaveLibrary& l) { return l.copy(kFactoryWave, kCopied); }, &why), why);
    const PluginVc2Waves::Now n = wavesSettled(*copied);
    check(n.own && copied->vc2Play().built() == made + 1, "the part should be made again on them, once");
    const Vc2KeyHeard was = vc2KeyHeard(*factory, kKey), is = vc2KeyHeard(*copied, kKey);
    check(was.peak > 0.0f && is.out == was.out,
          "a factory wave copied should play as at its own number, bit for bit: peaks " + std::to_string(was.peak)
              + " and " + std::to_string(is.peak));
    check(ownWavesOf(*copied).change([](Vc2WaveLibrary& l) { return l.remove(kCopied); }, &why), why);
    check(!wavesSettled(*copied).own && copied->vc2Play().player()->waves() == vc2Waves(),
          "the copy deleted, the part should play from the process's waves again");
}

void importPlays(TestChecks& check, const juce::File& work) {
    constexpr double kPitch = 440.0;
    juce::AudioBuffer<float> sine(1, static_cast<int>(kRate));
    for (int i = 0; i < sine.getNumSamples(); ++i)
        sine.setSample(0, i, 0.5f * static_cast<float>(std::sin(2.0 * std::numbers::pi * kPitch * i / kRate)));
    const juce::File wave = work.getChildFile("my sine.wav");
    check(writeWav(wave, sine, static_cast<int>(kRate), 16), "the wave should be written");
    const juce::File patch = patchOn(check, work, kMine, true);
    const auto low = vc2Processor(check, patch, kRate), high = vc2Processor(check, patch, kRate);
    const auto once = vc2Processor(check, patchOn(check, work, kMine, false), kRate);
    check(vc2KeyHeard(*low, kKey).peak == 0.0f, "an empty number should be silent");
    for (const auto& p : { low.get(), high.get(), once.get() }) {
        std::string why;
        check(ownWavesOf(*p).importFile(wave, std::nullopt, &why), "the wave should import: " + why);
        check(wavesSettled(*p).library.own(kMine), "the wave should be at the patch's number");
    }
    const Vc2KeyHeard c4 = vc2KeyHeard(*low, kKey), c5 = vc2KeyHeard(*high, kUp);
    // The default patch plays an octave down, so the sine's own pitch is C5's; two crossings a period
    const double whole = 2.0 * kPitch * static_cast<double>(c5.out.size()) / kRate;
    std::printf("vc2play waves: an imported 440 Hz sine at C4: peak %.4f, %d crossings; an octave up %d of %.0f\n",
                c4.peak, c4.crossings, c5.crossings, whole);
    check(c4.peak > 0.0f, "an imported wave should be heard");
    check(std::abs(c5.crossings - whole) < kNear * whole, "C5 should play the sine at its own pitch");
    check(std::abs(c4.crossings - whole / 2.0) < kNear * whole / 2.0, "and C4 an octave below it");
    check(vc2KeyHeard(*once, kKey).peak == 0.0f, "with Loop and Vari off rom.4 leaves an imported wave silent");
}
} // namespace

void vc2PlayWaveChecks(TestChecks& check, const juce::File& work) {
    copyPlays(check, work);
    importPlays(check, work);
    vc2PreviewChecks(check, patchOn(check, work, kFactoryWave));   // v811
}
