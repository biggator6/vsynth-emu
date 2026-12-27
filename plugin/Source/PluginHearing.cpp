// What the synth hears in place of the patch the parameters hold: see PluginHearing.h (v739).
#include "PluginHearing.h"
#include "PluginProcessor.h"

namespace {
bool holds(const std::vector<std::pair<int, int>>& values, int id) {
    return std::ranges::find(values, id, &std::pair<int, int>::first) != values.end();
}
} // namespace

// The count of moves goes up first, so processBlock gives the synth no controls until it has taken these zones, which go
// last: no block plays one patch's controls on the other's zones.  No set says no count back (zonesTaken 0)
void PluginHearing::send(const std::shared_ptr<const XtSynth::Zones>& set, const XtSynth::Controls* controls,
                         const Waves& waves) {
    PluginZoneModel& m = p_.zones_;
    auto sent = set ? std::make_shared<XtSynth::Zones>(*set) : nullptr;
    m.moves.store(sent ? m.moves.load() + 1 : 0);
    if (sent) {
        sent->move = false;
        sent->gen = m.moves.load();
    }
    controlsNow(controls);
    for (int k = 0; k < 2; ++k) p_.synth_.setSample(waves[(size_t)k], k);
    p_.synth_.setZones(std::move(sent));
}

void PluginHearing::controlsNow(const XtSynth::Controls* c) {
    const juce::SpinLock::ScopedLockType lock(controlsLock_);
    nextOn_ = c != nullptr;
    if (c) next_ = *c;
}

// The Multi Step Modulator stopped and the effects taken whole, as a patch's load has them
void PluginHearing::patchCame() {
    p_.synth_.msmPatch();
    p_.fx_.patchPending = true;
}

void PluginHearing::put(const PluginHeard& heard) {
    {
        const std::lock_guard<std::mutex> model(p_.zones_.lock);
        const std::lock_guard<std::mutex> waves(waveLock_);
        on_.store(true);
        send(heard.zones, &heard.controls, heard.waves);
    }
    {
        const std::lock_guard<std::mutex> lock(effectsLock_);
        effects_ = heard.effects;
        effectsOn_ = true;
    }
    p_.xtActive_.store(true);
    patchCame();
}

void PluginHearing::clear() {
    if (!on_.load()) return;
    {
        const std::lock_guard<std::mutex> model(p_.zones_.lock);
        const std::lock_guard<std::mutex> waves(waveLock_);
        on_.store(false);
        Waves own;
        {
            const juce::ScopedLock buffers(p_.bufferLock_);
            for (int k = 0; k < 2; ++k)
                if (p_.wave_[k].loaded.load()) own[(size_t)k] = p_.wave_[k].encoded;
        }
        send(p_.zones_.posted, nullptr, own);
    }
    {
        const std::lock_guard<std::mutex> lock(effectsLock_);
        effectsOn_ = false;
    }
    patchCame();
}

void PluginHearing::wave(std::shared_ptr<const XtEncoded> e, int osc) {
    const std::lock_guard<std::mutex> lock(waveLock_);
    if (!on_.load()) p_.synth_.setSample(std::move(e), osc);
}

void PluginHearing::zones(std::shared_ptr<const XtSynth::Zones> set) {
    if (!on_.load()) p_.synth_.setZones(std::move(set));
}

bool PluginHearing::effects(XtFxControl& c) {
    const std::lock_guard<std::mutex> lock(effectsLock_);
    if (effectsOn_) {
        for (const auto& [id, value] : effects_) {
            if (!holds(under_, id)) under_.emplace_back(id, c.get(id));
            c.set(id, value);
        }
        return true;
    }
    for (const auto& [id, value] : under_) c.set(id, value);
    under_.clear();
    return false;
}

const XtSynth::Controls* PluginHearing::controls() {
    const juce::SpinLock::ScopedTryLockType lock(controlsLock_);
    if (lock.isLocked()) {
        mineOn_ = nextOn_;
        if (mineOn_) mine_ = next_;
    }
    return mineOn_ ? &mine_ : nullptr;
}
