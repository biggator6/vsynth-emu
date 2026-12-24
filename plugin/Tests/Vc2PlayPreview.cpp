// VSynthEmuVc2PlayTest's checks of the WAVES page's Preview (v811; PluginVc2Preview.h, HARDWARE_FIRMWARE.md
// {#vc2-waves-page}), on a part with no note played: with the effects off each sample of the sound given out at its own
// pitch and place, rom.4's 12 bits up at the unit's level, but the block it ends in, which rom.4 never hears; asked again
// from its start, a mono sound on both sides, stopped at once, an empty one refused; nothing allocated in processBlock;
// and with the effects on, heard through rom.4's chip.
#include "Vc2PlayBuses.h"
#include "../Source/XtPreview.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace {
constexpr double kRate = 44100.0;
constexpr int kFrames = 100 * XtPreview::kFrames, kHeard = kFrames - XtPreview::kFrames;
constexpr int kNumber = 7, kFirst = 300, kSpread = 7000;   // the sound's Wave Number, its least sample, its samples'
constexpr int kBlocks = 12;                                // the host's: past the sound's end
constexpr int kEffectBlocks = 40;                          // and what the chip may hold
constexpr float kWordOut = 0x1p-18f;                       // a sample 12 bits up, at 2^-30 a word
constexpr float kOver = 4.0f;                              // the preview over what's heard without it

// A sound no two samples of which in a row are alike, none 0
PluginVc2Preview::Sound sound(int channels, int number) {
    PluginVc2Preview::Sound s;
    s.channels = channels;
    s.number = number;
    for (int i = 0; i < kFrames * channels; ++i) s.frames.push_back((int16_t)(kFirst + (i * 37) % kSpread));
    return s;
}

Vc2Buses::Played blocksOf(VSynthEmuProcessor& p, int blocks) {
    return Vc2Buses::play(p, Vc2Buses::Carrier::off, blocks * kVc2PlayBlock, kVc2PlayBlock, {});
}

float loudest(const std::vector<float>& out) {
    float most = 0.0f;
    for (const float x : out) most = std::max(most, std::fabs(x));
    return most;
}

// The samples out, from the first heard, that aren't the sound's and then none
int samplesOff(const std::vector<float>& out, const PluginVc2Preview::Sound& s) {
    const auto first = std::ranges::find_if(out, [](float x) { return x != 0.0f; });
    const size_t at = (size_t)(first - out.begin()) / 2;
    int off = 0;
    for (size_t i = 2 * at; i < out.size(); ++i) {
        const size_t frame = i / 2 - at, place = s.channels == 2 ? i - 2 * at : frame;
        const float want = frame < (size_t)kHeard ? (float)s.frames[place] * kWordOut : 0.0f;
        off += out[i] != want ? 1 : 0;
    }
    return off;
}

void dry(TestChecks& check, VSynthEmuProcessor& p) {
    PluginVc2Preview& preview = p.vc2Play().preview();
    check(loudest(blocksOf(p, kBlocks).out) == 0.0f, "the part should be silent with no note and no preview");
    check(!preview.play({}) && preview.playing() == 0, "a sound with no frames can't be played");
    for (const int channels : { 2, 1 }) {
        const PluginVc2Preview::Sound s = sound(channels, kNumber + channels);
        check(preview.play(s) && preview.playing() == s.number, "a preview asked for should be said");
        const Vc2Buses::Played r = blocksOf(p, kBlocks);
        const int off = samplesOff(r.out, s);
        check(loudest(r.out) > 0.0f && off == 0, "a preview of " + std::to_string(channels) + " sides: "
                                                     + std::to_string(off) + " samples not the sound's");
        check(r.allocations == 0, "a preview shouldn't allocate in processBlock");
        check(preview.playing() == 0, "a preview at its end should say so");
    }
    check(preview.play(sound(2, kNumber)), "a preview should be taken again");
    blocksOf(p, 2);
    check(preview.play(sound(1, kNumber + 1)) && preview.playing() == kNumber + 1, "and another in its place");
    const std::vector<float> replaced = blocksOf(p, 1).out;
    const size_t last = replaced.size() - 1;
    check(replaced[last] != 0.0f && replaced[last] == replaced[last - 1],
          "one in another's place should be the one heard: mono, both sides alike");
    preview.stop();
    blocksOf(p, 1);   // what was made and not yet heard
    check(preview.playing() == 0 && loudest(blocksOf(p, 2).out) == 0.0f, "a preview stopped should be silent");
}
} // namespace

void vc2PreviewChecks(TestChecks& check, const juce::File& file) {
    const auto p = vc2Processor(check, file, kRate);
    dry(check, *p);
    const auto wet = vc2ProcessorWithEffects(check, file, kRate);
    const float before = loudest(blocksOf(*wet, kEffectBlocks).out);
    check(wet->vc2Play().preview().play(sound(2, kNumber)), "a preview should be taken with the effects on");
    const float heard = loudest(blocksOf(*wet, kEffectBlocks).out);
    check(heard > kOver * before && heard > (float)kFirst * kWordOut,
          "a preview should be heard through the effects: " + std::to_string(before) + ", " + std::to_string(heard));
}
