#pragma once
// The WAVE page's row of the XT's SAMPLE screens' aids (v729; research/UI_DESIGN.md {#sample-edit-row}), under the
// edits': the point they move by name, Adjust and Zero Cross Search each way, Length Lock; and Original Tempo from the
// loop: its time signature, measures and beats (LoopMeter), the tempo rom.2 makes of them on the button that sets it,
// and the one the OSC has
#include "PluginProcessor.h"
#include "UiLoopMeter.h"
#include "UiTypedValue.h"
#include "UiWaveEdit.h"
#include <array>
#include <functional>
#include <memory>

class WaveAidsRow : public juce::Component {
public:
    static constexpr int kOscs = 2;
    // `shown`: the shown OSC's view
    WaveAidsRow(VSynthEmuProcessor& p, std::function<WaveEditView&()> shown);
    static constexpr int kHeight = 24;
    enum Button : size_t { kAdjustLeft, kAdjustRight, kZeroLeft, kZeroRight, kLock, kSetTempo, kButtons };
    enum Value : size_t { kBeats, kUnit, kMeasures, kBeat, kValues };
    juce::Button& button(Button b) { return *buttons_[b]; }
    juce::Slider& value(Value v) { return *values_[v]; }
    TypedValue& typed(Value v) { return *typed_[v]; }
    juce::String point() const { return point_.getText(); }
    juce::String tempo() const { return tempo_.getText(); }
    void refresh();
    void resized() override;

private:
    VSynthEmuProcessor& processor_;
    std::function<WaveEditView&()> shown_;
    std::array<std::unique_ptr<juce::TextButton>, kButtons> buttons_;
    std::array<std::unique_ptr<LearnSlider>, kValues> values_;
    std::array<std::unique_ptr<TypedValue>, kValues> typed_;
    juce::Label point_, tempo_;
    std::array<LoopMeter, kOscs> meters_;   // each OSC's
    LoopMeter& meter() { return meters_[static_cast<size_t>(shown_().osc())]; }
    LoopMeter::Loop loopNow();
    void setByHand();
    void setTempo();
};
