#pragma once
// Randomize's window (v740; research/UI_DESIGN.md {#patch-random}; PluginRandom.h does the work): the parts to change,
// each on or off by itself; the Amount; Change types; Randomize, which says which parts it left as they were and why;
// and Back, as many presses as there are to go back.  What is chosen is kept while the window is closed.  Opened from
// the patch box's menu, in a call-out at the patch's name.
#include "PluginRandom.h"
#include "UiParts.h"
#include <array>
#include <functional>

class PatchRandomView : public juce::Component {
public:
    // `done`: after each press, and each one gone back from
    PatchRandomView(VSynthEmuProcessor& p, std::function<void()> done);
    static void open(VSynthEmuProcessor& p, juce::Component& at, std::function<void()> done);
    static constexpr int kWidth = 420, kHeight = 206;
    void resized() override;
    void paint(juce::Graphics&) override;

    // For the checks
    juce::Button& partButton(XtBlendPart part) { return parts_[static_cast<size_t>(part)]; }
    juce::Slider& amount() { return amount_; }
    juce::Button& types() { return types_; }
    juce::Button& randomize() { return randomize_; }
    juce::Button& back() { return back_; }
    juce::String said() const { return said_.getText(); }

private:
    VSynthEmuProcessor& processor_;
    PluginRandom& random_;
    std::function<void()> done_;
    juce::Label title_, amountName_, said_;
    std::array<juce::TextButton, kXtBlendParts> parts_;
    juce::Slider amount_;
    juce::ToggleButton types_ { "Change types" };
    juce::TextButton randomize_ { "Randomize" }, back_ { "Back" };
    void show();   // which buttons can be pressed
    void press();
    void undo();
    void after(bool done, const juce::String& word);
};
