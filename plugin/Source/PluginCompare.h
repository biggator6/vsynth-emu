#pragma once
// Compare (v739; HARDWARE_FIRMWARE.md {#compare}) [MAN pp. 53, 76]: the saved patch heard, the one a Save would replace,
// while the patch being edited stays on the panel.  The saved one is loaded into a processor of its own, set as this one
// is, so it plays as a load would play it; what that one's synth would be given is then heard here (PluginHearing.h) and
// the other processor goes.  In a Rhythm Kit, the saved kit.  An edit made meanwhile ends it, as do a load, a save, a
// zone switch and the editor's closing.  Message thread, but for touch.
#include "PluginHearing.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <memory>
#include <string>

class PluginCompare : private juce::Timer, private juce::AudioProcessorListener {
public:
    enum class State { off, loading, on };
    explicit PluginCompare(VSynthEmuProcessor& p);
    ~PluginCompare() override;
    // The patch a Save would replace: the one browsed, where its file is there
    juce::File saved() const;
    // Loading, then on once its waves are encoded (tick); false, `why` saying why, with nothing saved to hear
    bool start(std::string* why = nullptr);
    void stop();
    State state() const { return state_; }
    // What the timer does: the saved patch heard once it's ready, and the end an edit asked for.  A test's too
    void tick();
    // Any thread: the patch being edited was changed
    void touch() { touched_.store(true); }

private:
    void timerCallback() override { tick(); }
    void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}   // a host's automation goes on
    void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin(juce::AudioProcessor*, int) override { touch(); }
    PluginHeard heardOf(VSynthEmuProcessor& other) const;

    VSynthEmuProcessor& p_;
    std::unique_ptr<VSynthEmuProcessor> other_;   // while loading
    State state_ = State::off;
    std::atomic<bool> touched_ { false };
};
