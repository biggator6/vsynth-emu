#pragma once
// Where XtSynth's output bus can go instead of straight to its stereo mix: XtFxUnit, the effect chip.  So XtSynth and its harnesses need nothing of the chip.
#include <cstdint>

// A word added onto one of the bus's int32 words as the SH-4's add does it: modulo 2^32 (v696: the preview's, onto MAIN)
inline int32_t xtBusAdd(int32_t word, int32_t added) {
    return (int32_t)((uint32_t)word + (uint32_t)added);
}

class XtBusSink {
public:
    virtual ~XtBusSink() = default;
    // Audio thread: `frames` frames of the bus, 8 floats each in the XT's units (XtSynth::frame), and ±1 stereo out.
    virtual void process(const float* frame, float* lr, int frames) = 0;
    // Audio thread, before process(): the outside input for the frames it takes, int32 L then R a frame at the XT's full
    // scale (XtExtIn.h's XtExtInFeed; v207).  A sink with no input slots has nothing to do with it.
    virtual void pushInput(const int32_t* lr, int frames) = 0;
    // Audio thread, before process(): int32 L then R a frame, added to MAIN L and R as the bus's words once it is
    // truncated, before the chip takes them (rom.2's 0x894db3e0: the sample PREVIEW's buffer, XtPreview.h; v696).  Only
    // the frames pushed, and only for the next process().
    virtual void pushMain(const int32_t* lr, int frames) = 0;
    // Audio thread, after process(): what the chip handed back for the EXT IN OSCs, int32 L then R a frame, words 4 and 5 of
    // each frame the XT's DMA returns (XtExtIn.h); nullptr for a sink that hands nothing back (v204)
    virtual const int32_t* returned() const { return nullptr; }
    // Audio thread, after process(): words 0 to 3 of each of those frames: the sampler's (v721; XtSampler.h), and word 1
    // the VC-2's mic (v806); nullptr for a sink that hands nothing back
    virtual const int32_t* sampled() const { return nullptr; }
};
