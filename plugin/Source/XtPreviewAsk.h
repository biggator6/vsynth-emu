#pragma once
// The WAVE page's PREVIEW asked of the audio thread, and what it plays read back (v696; XtPreview.h): the newest ask
// wins, packed in one atomic word so the audio thread never reads half of one, and taken at an XT block's start
// (XtSynthPreview.cpp); the OSC whose wave plays and its place shown after each block.  Nothing locks or allocates.
#include <atomic>
#include <cstdint>

class XtPreviewAsk {
public:
    static constexpr int kOscs = 2;
    // A place or an end the word holds, 31 bits each: 13.5 hours at 44.1 kHz, past any wave the XT's memory holds
    static constexpr long kMostFrames = 0x7fffffffL;
    enum class Kind { none, stop, start };
    struct Ask {
        Kind kind = Kind::none;
        int osc = 0;
        long from = 0, to = 0;
    };

    // Message thread: OSC `osc`'s wave played from `from` to `to`, in its frames; false, nothing asked, for an OSC or
    // a frame the word can't hold
    bool start(int osc, long from, long to) {
        const bool fits = osc >= 0 && osc < kOscs && from >= 0 && from <= kMostFrames && to >= 0 && to <= kMostFrames;
        if (fits)
            word_.store((kStartCode + (uint64_t)osc) | ((uint64_t)from << kFromBit) | ((uint64_t)to << kToBit),
                        std::memory_order_release);
        return fits;
    }
    void stop() { word_.store(kStopCode, std::memory_order_release); }
    // Audio thread, at a block's start: the newest ask, once
    Ask take() {
        const uint64_t w = word_.exchange(0, std::memory_order_acq_rel);
        const uint64_t code = w & kCodeMask;
        if (code < kStartCode) return { code == kStopCode ? Kind::stop : Kind::none, 0, 0, 0 };
        return { Kind::start, (int)(code - kStartCode), (long)((w >> kFromBit) & (uint64_t)kMostFrames),
                 (long)(w >> kToBit) };
    }
    // Audio thread, after the block: the OSC whose wave plays, -1 for none, and its place
    void show(int osc, long place) {
        place_.store(place, std::memory_order_release);
        osc_.store(osc, std::memory_order_release);
    }
    // Any thread: what plays
    int osc() const { return osc_.load(std::memory_order_acquire); }
    long place() const { return place_.load(std::memory_order_acquire); }

private:
    // The word: a code in its two low bits (0 none, 1 stop, 2 + OSC a start), the place from bit 2, the end from bit 33
    static constexpr uint64_t kCodeMask = 3, kStopCode = 1, kStartCode = 2;
    static constexpr int kFromBit = 2, kToBit = 33;
    std::atomic<uint64_t> word_ { 0 };
    std::atomic<int> osc_ { -1 };
    std::atomic<long> place_ { 0 };
};
