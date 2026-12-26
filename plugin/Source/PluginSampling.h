#pragma once
// The SAMPLING page's recorder (v721; research/UI_DESIGN.md {#sampling-page}, HARDWARE_FIRMWARE.md {#sampler}): the
// XT's RESAMPL, its own MAIN recorded, or (v722) its input, from Start or the trigger Start waits for. Armed, a take's
// memory is made (d-33: five minutes, only while there is a take) and the effect chip is asked for the sampler's
// routing; Start and Stop are the XT's; the take is then played, kept or let go.  Kept (d-32), it is written by the
// XT's own writer as the wave of its project at the next free number of the folder the user chose, and loaded on an
// OSC; until then there is no file, and one that won't write leaves the take. The settings are the chosen one's of the
// XT's eight templates (v725, PluginSamplingTemplates.h); they and the folder are in settings.xml, for every project
// and format.
#include "PluginSamplingTemplates.h"
#include "XtFxControl.h"
#include "XtSampling.h"
#include "XtSamplerLevels.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <atomic>
#include <memory>

class VSynthEmuProcessor;

class PluginSampling : private juce::AsyncUpdater {
public:
    static constexpr int kRate = 44100, kMostSeconds = 300;        // [d-33]
    // The SAMPLING screen's settings, each an int in its range (range()): Sampling Type (STEREO, MIX, L, R), Pre Gain in
    // dB, Input Source (RESAMPL or the input), Trigger Mode (XtSampler::Trigger), Trigger Level as its descriptor
    // counts it, Pre Trigger in tens of milliseconds; the pre-effect's (v724): PreEffect Type (OFF, COMP+NS, LMT+NS, NS)
    // and its eleven values, in rom.2's order of them (0x4fe on); and the metronome's (v723): Metro Type
    // (XtMetronome::Type), its Level, Count In in measures, and Beat's numerator and denominator (2 to the 1 to 5)
    enum Setting : size_t {
        kType, kPreGain, kSource, kTrigger, kLevel, kPreTrigger,
        kPreEffect, kCompSustain, kCompAttack, kCompTone, kCompLevel, kLimitRatio, kLimitThreshold, kLimitRelease,
        kLimitTone, kLimitLevel, kNoiseThreshold, kNoiseRelease,
        kMetronome, kClickLevel, kCountIn, kBeats, kUnit,
        kSettings
    };
    struct Range { int least, most, first; };
    static const Range& range(Setting s);
    enum Source { kResample, kInput };

    // off, no take; arming, until the chip's routing plays; ready to start; waiting for its trigger (v722); its measures
    // counted in (v723); recording; done, stopped, the take whole; keeping, its file being written
    // In a take's order, which start() and started() go by
    enum class Phase { off, arming, ready, waiting, counting, recording, done, keeping };

    PluginSampling(VSynthEmuProcessor& p, XtSampling& sampler);
    ~PluginSampling() override;

    // ── The message thread ──
    Phase phase();
    void arm();                                  // a new take in place of any other: ARM, and RETRY
    void start();                                // from ready; and from waiting or the count-in, at once
    void stop() { sampler_.stop(); }
    void play(bool on) { sampler_.play(on); }    // from done
    void cancel();
    // OK: the take written into the folder and loaded on OSC `osc`; false with no take done or no folder chosen
    bool keep(int osc);
    double seconds();                            // recorded, and the most there is
    static constexpr double mostSeconds() { return kMostSeconds; }
    bool playing();
    float meter(int side) { return sampler_.meter(side); }

    int get(Setting s) const;                    // the chosen template's
    // A take not started is armed again in it, but for Pre Gain and the pre-effect, which only the routing has, and the
    // metronome's Level; not once it is started
    void set(Setting s, int value);
    // ── The templates (v725, PluginSamplingTemplates.cpp): all of them at rest too once a take is started ──
    const SamplingTemplates& templates() const { return templates_; }
    bool readTemplates();                        // the factory's, the first time there is a ROM: false before
    void chooseTemplate(size_t t);
    void renameTemplate(const juce::String& name);
    bool factoryTemplates();                     // all eight the factory's again, but for Metro Type, OFF (d-47)
    // All eight from the project `project` is the folder of, and into it; false, and why
    bool loadTemplates(const juce::File& project, juce::String& why);
    bool saveTemplates(const juce::File& project, juce::String& why);
    static constexpr int kPreTriggerMs = 10;     // [MAN] a step of Pre Trigger
    bool readLevels();                           // Trigger Level's words, read from the ROM once there is one: false before
    // The metronome's sound, read from rom.2 once; none without it.  Real Rec's too (v741)
    std::shared_ptr<const XtMetronomeSound> metronomeSound();
    bool knowsLevels() const { return levels_.loaded(); }
    float decibels(int level) const { return levels_.decibels(level); }   // a Trigger Level's, of full scale
    const std::string& shownLevel(int level) const { return levels_.text(level); }   // and as the XT shows it
    juce::File folder() const { return folder_; }   // the one chosen, or none
    bool setFolder(const juce::File& f);         // kept; false, and not, for one that can't be written in
    juce::File firstFolder() const;              // where the picker opens

    // ── The audio thread, before the block they come in is rendered (v722) ──
    void heard(const juce::MidiMessage& m);      // as it reaches the synth: NOTE's trigger, or a sequencer's start
    // The host's transport, whose start and stop are a sequencer's (d-35), and whether it renders to a file, the
    // metronome silent then (v723, d-36)
    void transport(bool moving, bool rendering);

    // ── The effects' control thread, each tick, one or the other ──
    void route(XtFxControl& c);    // the chip asked for the routing wanted, and watched until it plays
    // No chip in the path: the same wait, and (v724) with a pre-effect on, a chip of the sampler's own from the image
    // `rom`, made the first time one is needed
    void withoutChip(const juce::String& rom);

private:
    void want(bool routed, bool again = false);  // `again`: asked for anew, though it is the same
    void settle(uint32_t ask, bool busy);        // the ask played once it has gone unbusy for the fades' time
    bool started();                              // waiting to recording: what's set rests
    XtTake::Click click();                       // the metronome as it is set, its sound read once it is on
    void handleAsyncUpdate() override;           // a kept wave written, loaded on its OSC
    VSynthEmuProcessor& processor_;
    XtSampling& sampler_;
    static XtTemplate firstTemplate();           // before the firmware's: each setting its range's first
    void setAll();
    void setUpAgain();                           // a take not started, armed again
    SamplingTemplates templates_;
    std::string templatesTried_;                 // the image the factory's were last read from, whether or not they were
    XtSamplerLevels levels_;
    std::shared_ptr<const XtMetronomeSound> sound_;
    bool moving_ = false;                        // the audio thread's: the host's transport, the block before
    juce::File folder_;
    std::atomic<bool> keeping_ { false };
    juce::CriticalSection keptLock_;
    juce::File kept_;                            // written, not yet loaded; under the lock, with its OSC
    int keptOsc_ = 0;
    // The routing wanted: a count that moves with each ask, whether there is one, and what the chip is asked for
    struct Wanted {
        uint32_t ask = 0;
        bool on = false;
        XtFxSampling chip;
        bool operator==(const Wanted&) const = default;
    };
    Wanted wanted() const;
    XtFxUnit* ownChip(const juce::String& rom);  // the control thread's: made, or none that starts
    juce::CriticalSection wantedLock_;           // the message thread's and the control thread's
    Wanted wanted_;                              // under it
    std::unique_ptr<XtFxUnit> own_;
    juce::String ownTried_;                      // the image it was last made from, whether or not it started
    std::atomic<uint32_t> routed_ { 0 };         // the ask whose routing plays
    int settled_ = 0;                            // the control thread's: ticks since the chip had it all
    uint32_t settling_ = 0;                      // and of which ask
};
