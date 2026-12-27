// XtSynth's output: the bus to the plugin's stereo, through the effects or straight, and the render at the host's rate
// (moved from XtSynth.cpp as they stood, v204; busOut takes what the chip hands back for the EXT IN OSCs).
#include "XtSynth.h"

#include <algorithm>
#include <cmath>
#include <cstring>

// What the plugin plays: through the effects if they're in, or the pairs that reach the outs.  Without them MULTI has no MFX, and the sends no effects, to go to.
// At the XT's level both ways: a full-scale wave, 2^31 in the frame, comes out at ⅛, as it leaves the chip (XtFxUnit), by Out Gain for TG's −24 and the chip's +6 dB.  A power of two moves no bits.
// The outside input's block (v207) goes the way the bus goes, so the two ways are one decision: into the chip's slots
// before it runs, or as the chip would hand it back.  Both reach the EXT IN OSCs the next block, a frame late.
void XtSynth::busOut(float* lr) {
    previewBlock();   // v696: the WAVE page's PREVIEW, whose words go onto MAIN as the bus leaves (XtSynthPreview.cpp)
    const int32_t* main = previewPlayer.heard() ? previewPlayer.words() : nullptr;
    XtExtInFeed* feed = input.feed();
    const int32_t* outside = feed ? feed->block() : nullptr;
    if (XtBusSink* s = sinkOn ? sink.load(std::memory_order_acquire) : nullptr) {
        if (outside) s->pushInput(outside, 32);
        if (main) s->pushMain(main, 32);
        s->process(frame, lr, 32);
        // what the chip hands back of the input: the EXT IN OSCs' next block (v204; XtExtIn.h, XtBus.h)
        if (const int32_t* back = s->returned()) input.push(back, 32);
        if (const int32_t* words = s->sampled()) sampler.block(words);   // v721: and of MAIN, for the sampler
        sampler.click(lr);   // v723: its metronome, after what it records
        arpRecording.click(lr);   // v741: and Real Rec's
        return;
    }
    sampler.withoutChip(frame, main, outside);   // v721
    if (outside) feed->withoutChip(input, outside);
    for (int i = 0; i < 32; ++i) {
        const float* f = frame + kFrameWords * i;
        lr[2 * i] = (f[FrameMultiL] + f[FrameMainL] + f[FrameDirL]) * 0x1p-34f;
        lr[2 * i + 1] = (f[FrameMultiR] + f[FrameMainR] + f[FrameDirR]) * 0x1p-34f;
    }
    // v696: the preview's words on MAIN at the level they reach the chip at: the frame is the XT's bus × 16 (the chip's
    // frameGain undoes rom.2's Out Gain for TG's −24), played at 2^-34, so a bus word at 2^-30
    if (main) for (int i = 0; i < 64; ++i) lr[i] += (float)main[i] * 0x1p-30f;
    sampler.click(lr);   // v723
    arpRecording.click(lr);
}

// The bus's blocks at the host's rate, through XtRateOut (v455: its render moved there as it stood)
void XtSynth::render(float* left, float* right, int n) {
    pickUpSample();
    out.render(left, right, n, [this] { mixBlock(out.append(32)); });
    hostFrames += n;
}
