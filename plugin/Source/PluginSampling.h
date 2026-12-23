#pragma once
// The SAMPLING page's recorder (v721; research/UI_DESIGN.md {#sampling-page}, HARDWARE_FIRMWARE.md {#sampler}): the XT's
// RESAMPL, its own MAIN recorded.  Armed, a take's memory is made (d-33: five minutes, only while there is a take) and
// the effect chip is asked for the sampler's routing; Start and Stop are the XT's; the take is then played, kept or let
// go.  Kept (d-32), it is written by the XT's own writer as the wave of its project at the next free number of the
// folder the user chose, and loaded on an OSC; until then there is no file, and one that won't write leaves the take.
// Sampling Type, Pre Gain and the folder are in settings.xml, for every project and format.
#include "XtSampling.h"
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <atomic>

class VSynthEmuProcessor;
class XtFxControl;

class PluginSampling : private juce::AsyncUpdater {
public:
    static constexpr int kRate = 44100, kMostSeconds = 300;        // [d-33]
    static constexpr int kLowestGain = -12, kHighestGain = 36;     // [FW] Pre Gain's descriptor (0x4fd), in dB
    static constexpr int kTypes = 4;                               // STEREO, MIX, L, R

    // off, no take; arming, until the chip's routing plays; ready to start; recording; done, stopped, the take whole;
    // keeping, its file being written
    enum class Phase { off, arming, ready, recording, done, keeping };

    PluginSampling(VSynthEmuProcessor& p, XtSampling& sampler);
    ~PluginSampling() override;

    // ── The message thread ──
    Phase phase();
    void arm();                                  // a new take in place of any other: ARM, and RETRY
    void start();                                // from ready
    void stop() { sampler_.stop(); }
    void play(bool on) { sampler_.play(on); }    // from done
    void cancel();
    // OK: the take written into the folder and loaded on OSC `osc`; false with no take done or no folder chosen
    bool keep(int osc);
    double seconds();                            // recorded, and the most there is
    static constexpr double mostSeconds() { return kMostSeconds; }
    bool playing();
    float meter(int side) { return sampler_.meter(side); }

    int type() const { return type_; }
    int preGain() const { return preGain_; }
    void setType(int type);                      // a take that hasn't started is armed again in it
    void setPreGain(int dB);                     // both ignored while it records
    juce::File folder() const { return folder_; }   // the one chosen, or none
    bool setFolder(const juce::File& f);         // kept; false, and not, for one that can't be written in
    juce::File firstFolder() const;              // where the picker opens

    // ── The effects' control thread, each tick, one or the other ──
    void route(XtFxControl& c);    // the chip asked for the routing wanted, and watched until it plays
    void withoutChip();            // no chip in the path: the same wait

private:
    void want(bool routed);
    void settle(uint32_t ask, bool busy);        // the ask played once it has gone unbusy for the fades' time
    bool started();                              // recording: what's set rests
    void handleAsyncUpdate() override;           // a kept wave written, loaded on its OSC
    VSynthEmuProcessor& processor_;
    XtSampling& sampler_;
    int type_ = 0, preGain_ = 0;
    juce::File folder_;
    std::atomic<bool> keeping_ { false };
    juce::CriticalSection keptLock_;
    juce::File kept_;                            // written, not yet loaded; under the lock, with its OSC
    int keptOsc_ = 0;
    // The routing wanted, one word: a count that moves with each ask, the Type, the gain, and whether there is one
    struct Wanted {
        uint32_t ask = 0;
        int8_t type = 0, preGain = 0;
        bool on = false;
        bool operator==(const Wanted&) const = default;
    };
    std::atomic<Wanted> wanted_ { Wanted {} };
    std::atomic<uint32_t> routed_ { 0 };         // the ask whose routing plays
    int settled_ = 0;                            // the control thread's: ticks since the chip had it all
    uint32_t settling_ = 0;                      // and of which ask
};
