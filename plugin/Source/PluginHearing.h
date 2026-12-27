#pragma once
// What the synth hears in place of the patch the parameters hold (v739; HARDWARE_FIRMWARE.md {#compare}): controls, a
// patch's zones, the panel's two waves and the effects' values, put over the processor's own at the synth's three feeds.
// The parameters, the session and the waves being edited stay as they are, so clearing it gives them back exactly and a
// host hears of nothing.  While it's on, an encode or a zone set the processor makes is kept and not sent; clearing sends
// what is current then.
#include "XtSynth.h"
#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <type_traits>
#include <utility>
#include <vector>

class VSynthEmuProcessor;
class XtFxControl;

struct PluginHeard {
    XtSynth::Controls controls;
    std::shared_ptr<const XtSynth::Zones> zones;
    using Waves = std::array<std::shared_ptr<const XtEncoded>, 2>;   // each OSC's of the panel's
    Waves waves;
    std::vector<std::pair<int, int>> effects;   // each by the firmware's ID, and its value
};

static_assert(std::is_trivially_copyable_v<XtSynth::Controls>);   // copied on the audio thread

class PluginHearing {
public:
    explicit PluginHearing(VSynthEmuProcessor& p) : p_(p) {}
    // Message thread.  Every voice stops, as at a patch's load
    void put(const PluginHeard& heard);
    void clear();
    bool on() const { return on_.load(); }

    // The feeds, never the audio thread's: an OSC's wave of the panel's, or a set of zones (under the zone model's lock),
    // to the synth unless something else is heard
    void wave(std::shared_ptr<const XtEncoded> e, int osc);
    void zones(std::shared_ptr<const XtSynth::Zones> set);
    // The effects' tick: the values heard into the driver's store; false when they are the processor's own to set, those
    // it has no value for back as they were
    bool effects(XtFxControl& c);

    // Audio thread, each block: the controls heard, null for the parameters'.  It never waits
    const XtSynth::Controls* controls();

private:
    using Waves = PluginHeard::Waves;
    // All three to the synth, the controls held until it has taken the zones (processBlock); under both locks
    void send(const std::shared_ptr<const XtSynth::Zones>& set, const XtSynth::Controls* controls, const Waves& waves);
    void controlsNow(const XtSynth::Controls* c);
    void patchCame();

    VSynthEmuProcessor& p_;
    std::atomic<bool> on_ { false };
    std::mutex waveLock_;
    juce::SpinLock controlsLock_;               // next_ and nextOn_
    XtSynth::Controls next_, mine_;             // mine_ the audio thread's copy
    bool nextOn_ = false, mineOn_ = false;
    std::mutex effectsLock_;
    std::vector<std::pair<int, int>> effects_, under_;   // those heard; the driver's before them, where nothing sets them
    bool effectsOn_ = false;
};
