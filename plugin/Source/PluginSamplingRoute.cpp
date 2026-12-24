// The SAMPLING page's recorder and the effect chip (PluginSampling.h; v721, out of PluginSampling.cpp in v724): the
// routing a take wants, asked for on the message thread, and sent on the effects' control thread, to the plugin's chip
// or, with Effects off and a pre-effect on, to one of the sampler's own.
#include "PluginSampling.h"
#include <optional>

namespace {
// Ticks of the control thread (10 ms) from the chip having the routing's words to its fades having played: 0.2 s of them
// (xt_fx control's lead), and a tick over
constexpr int kFadeTicks = 21;
}

PluginSampling::Wanted PluginSampling::wanted() const {
    const juce::ScopedLock lock(wantedLock_);
    return wanted_;
}

void PluginSampling::want(bool routed, bool again) {
    const Wanted w = wanted();
    Wanted asked { w.ask, routed, { get(kType), get(kPreGain), get(kSource) == kInput, {} } };
    for (size_t v = 0; v < asked.chip.preEffect.size(); ++v)
        asked.chip.preEffect[v] = static_cast<int8_t>(get(static_cast<Setting>(kPreEffect + v)));
    if (!again && (asked == w || (!routed && !w.on))) return;
    ++asked.ask;
    const juce::ScopedLock lock(wantedLock_);
    wanted_ = asked;
}

void PluginSampling::route(XtFxControl& c) {
    const Wanted w = wanted();
    c.sample(w.on ? std::optional(w.chip) : std::nullopt);
    settle(w.ask, c.pending() || !c.drained());
}

// The driver starts with every effect at Thru or Off, which is all the take wants of it
XtFxUnit* PluginSampling::ownChip(const juce::String& rom) {
    if (own_ || rom == ownTried_) return own_.get();
    ownTried_ = rom;
    auto made = std::make_unique<XtFxUnit>(rom.toRawUTF8());

    made->settle();
    if (made->ok()) own_ = std::move(made);
    return own_.get();
}

// The copy's own DC is taken out from the take's arming, so it is given the chip's time to settle in.  A pre-effect is
// the chip's program: with no chip to run it the take stays arming, never recorded without it
void PluginSampling::withoutChip(const juce::String& rom) {
    const Wanted w = wanted();
    const bool needed = w.on && w.chip.preEffect[0] != 0;
    XtFxUnit* own = needed ? ownChip(rom) : nullptr;
    sampler_.setChip(own);
    if (own) {
        XtFxControl& c = own->control();
        c.sample(w.chip);
        c.tick();   // sends it all: the queue is empty as it begins, and longer than the driver's longest change
        settle(w.ask, c.pending() || !c.drained());
        return;
    }
    settle(w.ask, needed);
}

void PluginSampling::settle(uint32_t ask, bool busy) {
    if (settling_ != ask || busy) {
        settling_ = ask;
        settled_ = 0;
        return;
    }
    if (settled_ < kFadeTicks) ++settled_;
    else routed_ = ask;
}
