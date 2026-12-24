#pragma once
// A wave of the VC-2's library heard from the WAVES page (v811; HARDWARE_FIRMWARE.md {#vc2-waves-page}): its frames as
// they are, at their own pitch, by rom.4's preview player (XtPreview, which xt_preview holds to rom.4's as to rom.2's),
// into the part's MAIN before the effects, where rom.4's audio task adds them (0x89396300).  The page asks on the message
// thread; the part's blocks play on the audio's.  Nothing locks or allocates there: the frames asked for are swapped in
// whole, and those they replace let go once no block runs.
#include "XtPreview.h"
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

class PluginVc2Preview final {
public:
    // A sample's frames, its channels interleaved, and the Wave Number it's of
    struct Sound {
        std::vector<int16_t> frames;
        int channels = 1, number = 0;
    };
    // `blockRuns` is up for as long as a block of the audio thread's lasts, which takes the player at its start (taken)
    explicit PluginVc2Preview(const std::atomic<bool>& blockRuns) : blockRuns_(blockRuns) {}
    // Message thread: the sound from its start to its end, in place of any that plays; false for one with no frames
    [[nodiscard]] bool play(Sound sound);
    void stop() { ask(nullptr); }
    int playing() const;   // the Wave Number asked for and not yet ended, 0 for none
    // Audio thread, at a block's start: the player, on what was asked for last
    XtPreview* taken();

private:
    struct Asked {
        Sound sound;
        uint64_t id = 0;
    };
    void ask(std::unique_ptr<const Asked> next);
    const std::atomic<bool>& blockRuns_;
    std::unique_ptr<const Asked> asked_;   // the message thread's; live_ is what the audio thread sees of it
    std::atomic<const Asked*> live_ { nullptr };
    uint64_t asks_ = 0;
    std::atomic<uint64_t> ended_ { 0 };    // the last ask that played to its end
    XtPreview player_;                     // these two the audio thread's
    uint64_t taken_ = 0;
};
