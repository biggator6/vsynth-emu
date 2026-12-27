#pragma once
// XtSynth's output bus and what the effects' driver reads of it: moved from XtSynth.h as they stood (v682), a base of
// XtSynth, which mixes the bus (XtSynthBlock.cpp) and hands it on (busOut, XtSynthOut.cpp).  No JUCE.
#include "XtArpRecording.h"
#include "XtBus.h"
#include "XtPreview.h"
#include "XtPreviewAsk.h"
#include "XtSampling.h"
#include <atomic>

class XtSynthBus {
public:
    // The whole output bus of the block just mixed, in the XT's units: 8 words a frame, MAIN L, R, the Reverb and Chorus
    // sends, MULTI L, R, DIR L, R (0x894f5720).  Through the effects.  A sink goes in once, from any thread, and lives as
    // long as this; useBusSink is the audio thread's, between blocks.  A tone can be switched between the two as it sounds.
    void setBusSink(XtBusSink* s) { sink.store(s, std::memory_order_release); }
    void useBusSink(bool on) { sinkOn = on; }
    // What the effects' driver is told, for the control thread: the Patch Tempo; the outside clock's ms over six clocks,
    // 0 on the patch's own; and the Matrix's MFX-PRM1…3 as a tone's last update left them.
    int fxPatchTempo() const { return fxTempo.load(std::memory_order_relaxed); }
    int fxClockSix() const { return fxSix.load(std::memory_order_relaxed); }
    int fxMatrix(int i) const { return fxPrm[i].load(std::memory_order_relaxed); }
    // v696: the WAVE page's PREVIEW, asked and read back from any thread (XtPreviewAsk.h), played into the bus at each
    // block's end (XtSynthPreview.cpp)
    XtPreviewAsk& preview() { return previewAsk; }
    XtSampling& sampling() { return sampler; }   // v721: the sampler, its take given and read (XtSampling.h)
    XtArpRecording& recording() { return arpRecording; }   // v741: the arpeggio's Real Rec and Step Rec

protected:
    XtSampling sampler;
    XtArpRecording arpRecording;
    XtPreviewAsk previewAsk;
    XtPreview previewPlayer;   // rom.2's one sample preview player (XtPreview.h)
    int previewOsc = -1;       // the OSC whose wave it was started on
    std::atomic<XtBusSink*> sink { nullptr };
    std::atomic<int> fxTempo { 1200 }, fxSix { 0 };
    mutable std::atomic<int> fxPrm[3] { {0}, {0}, {0} };
    bool sinkOn = false;
    static constexpr int kFrameWords = 8;
    enum FrameWord : int { FrameMainL, FrameMainR, FrameReverb, FrameChorus, FrameMultiL, FrameMultiR, FrameDirL, FrameDirR };
    float frame[32 * kFrameWords] = {};
};
