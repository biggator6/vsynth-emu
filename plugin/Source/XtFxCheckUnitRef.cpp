// xt_fx's unit against the reference (v274): XtFxUnit's process(), the frame into the chip at the image's gain and the
// mix and DIR out, against the same driver on JE-8086's chip given each frame as the image's own truncation gives it, the
// whole state each sample, with edits from the image's own ranges between.  The outside input's slots are silent on
// both.  Where DIR goes nowhere (rom.4), DIR out must stay silent.  XT_FX_MAIN only.
#ifdef XT_FX_MAIN
#include "XtFxCheckNoise.h"
#include "XtFxCheckUnit.h"

namespace xtfxcheck {
namespace {
constexpr int kFrameWords = 8;         // the frame's words, the first of InputNoise's inputs
constexpr int kInputSlots = InputNoise::kCount - kFrameWords;
constexpr int kSides = 2, kAnalogAt = InputNoise::kCount - kSides;   // v805: the analog pair, the last of its inputs

// The bus a block of 32 frames at a time: noise for the frame's words at the firmware's units, with a fraction under a
// chip word's step so the truncation's direction shows; then the image's truncation of it, and the same frames as the
// plugin's bus gives them to the unit, the firmware's over the check's own gain
struct FrameBlock {
    static constexpr int kFrames = Truncation::kWords / kFrameWords;
    const UnitWay& way;
    InputNoise noise;
    Rng fraction;
    Truncation fw;
    float firmware[Truncation::kWords] = {}, plugin[Truncation::kWords] = {};
    int32_t words[Truncation::kWords] = {}, analog[kSides * kFrames] = {};
    int at = kFrames;
    FrameBlock(const char* rom, const UnitWay& w, uint32_t seed)
        : way(w), noise(seed), fraction(seed + 1), fw(rom, w) {}
    // Moves to the next frame, from `sample` on; false when the image's truncation faults
    bool next(long sample) {
        if (++at < kFrames) return true;
        at = 0;
        for (int f = 0; f < kFrames; f++) {
            int32_t x[InputNoise::kCount];
            noise.next(sample + f, x);
            for (int w = 0; w < kFrameWords; w++) {
                const int i = kFrameWords * f + w;
                firmware[i] = (float)x[w] * 256.0f + (float)(fraction.below(511) - 255);
                plugin[i] = firmware[i] / way.frameGain;
            }
            for (int s = 0; s < kSides; s++) analog[kSides * f + s] = x[kAnalogAt + s];
        }
        return fw.run(firmware, words);
    }
    const float* frame() const { return plugin + kFrameWords * at; }
    int32_t word(int w) const { return words[kFrameWords * at + w] >> 8; }
    const int32_t* input() const { return analog + kSides * at; }   // v805: the analog pair's chip words
};
} // namespace

void unitAgainstReference(const char* rom, int randomEvents, uint32_t seed, const UnitWay& way, const char* what,
                          const BothEdits& edits) {
    auto ref = std::make_unique<Reference>();
    auto unit = std::make_unique<XtFxUnit>(rom, way.fx.image);
    auto block = std::make_unique<FrameBlock>(rom, way, seed);
    long samples = 0, different = 0, firstAt = -1, outs = 0, dir = 0, faults = 0;
    std::string where;
    const auto sample = [&] {
        faults += block->next(samples) ? 0 : 1;
        int32_t in[kSides] = {};   // v805: the analog input's words, with edits of it alone
        if (edits) std::copy_n(block->input(), kSides, in);
        const int32_t whole[kSides] = { in[0] * 256, in[1] * 256 };
        const std::array<float, 2> lr = playInput(*unit, whole, block->frame());
        auto& rt = ref->runtime();
        for (int w = 0; w < kFrameWords; w++) rt.writeGram(block->word(w), (uint8_t)InputNoise::kInputs[w]);
        for (int i = 0; i < kInputSlots; i++) {   // v815: the USB pair, then the analog, which has its own below
            const bool usb = way.fx.image.feedsUsb && i < kSides;
            rt.writeGram(usb ? in[i] : 0, (uint8_t)InputNoise::kInputs[kFrameWords + i]);
        }
        for (int i = 0; i < kSides; i++) rt.writeGram(in[i], (uint8_t)InputNoise::kInputs[kAnalogAt + i]);
        ref->runProgram(768);
        ref->sync();
        samples++;
        const std::string d = differs(unit->chip(), *ref, samples % 2048 == 0);
        if (!d.empty()) {
            if (!different) {
                firstAt = samples;
                where = d;
            }
            different++;
        }
        // one-off: the outputs as the check reads them, apart from XtFxUnit::process's: the mix, then DIR, a side each
        const float dirs = way.dirOut ? 1.0f : 0.0f;   // v805: DIR in the output or left out of it
        const float left = XtFxUnit::fromChip(rt.readGram(0xa1)) + dirs * XtFxUnit::fromChip(rt.readGram(0xa5));
        const float right = XtFxUnit::fromChip(rt.readGram(0xa3)) + dirs * XtFxUnit::fromChip(rt.readGram(0xa7));
        outs += left != lr[0] || right != lr[1];
        dir += !way.dirOut && !edits && (rt.readGram(0xa5) != 0 || rt.readGram(0xa7) != 0);
    };
    DirectBus bus(*ref);
    bus.sample = sample;
    XtFxControl direct(rom, &bus, way.fx.image);                    // starts the reference: its start's waits run samples
    Editor ed(rom, unit->control(), seed + 2, way.fx);
    for (int i = 0; i < randomEvents; i++) {
        if (edits) edits(unit->control(), direct, ed.r);
        else {
            const Edit e = ed.any();
            apply(unit->control(), e);
            apply(direct, e);
        }
        const int after = ed.r.below(4) ? ed.r.below(64) : ed.r.below(2048);
        for (int s = 0; s < after; s++) sample();
    }
    if (different && xtSwitch("XT_FX_FIRST"))
        std::printf("  %s %s through the unit: first at sample %ld, %s\n", way.whose, what, firstAt, where.c_str());
    if ((outs || dir || faults) && xtSwitch("XT_FX_FIRST"))
        std::printf("  %s %s through the unit: %ld outputs apart, %ld with DIR out, %ld faults\n", way.whose, what, outs,
                    dir, faults);
    const bool ran = unit->ok() && direct.ok();
    if (!ran) std::printf("  %s %s through the unit: a fault: %s %s\n", way.whose, what,
                          unit->control().error().c_str(), direct.error().c_str());
    std::printf("%s %s through the unit against the reference: %ld samples, %ld different\n", way.whose, what, samples,
                different + outs + dir + faults + (ran ? 0 : 1));
}
} // namespace xtfxcheck
#endif
