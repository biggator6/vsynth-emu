#pragma once
// D's SAMPLING page (v721; research/UI_DESIGN.md {#sampling-page}): the XT's SAMPLING screen for RESAMPL.  The RESAMPLE
// card: its buttons, the line saying what it does or waits for, the time and the sound's two levels; the SETTINGS card:
// Sampling Type, Pre Gain, the OSC a kept wave loads on and the folder it is kept in.  All of it the processor's
// PluginSampling, read by refresh(), the editor's timer's; none of it a parameter.
#include "PluginProcessor.h"
#include "UiCard.h"
#include "UiKnob.h"
#include "UiParts.h"
#include <array>
#include <memory>

// The sound's levels: a bar a word, its peak in dB beside it, falling back between reads
class SamplingMeter : public juce::Component {
public:
    void show(const std::array<float, XtTake::kMeters>& now, bool live);
    float level(int side) const { return levels_[static_cast<size_t>(side)]; }   // for the checks
    void paint(juce::Graphics& g) override;

private:
    std::array<float, XtTake::kMeters> levels_ {};
};

class SamplingPage : public juce::Component {
public:
    explicit SamplingPage(VSynthEmuProcessor& p);
    // The buttons in kButtonDefs' order, from the title line's right
    enum Button : size_t { kKeep, kCancel, kPreview, kStop, kStart, kArm, kButtons };
    juce::Button& button(Button b) { return *buttons_[b]; }
    juce::Slider& gain() { return gain_.dial(); }
    Ui::Segmented& types() { return *types_; }
    SamplingMeter& meter() { return meter_; }
    juce::String said() const { return line_.getText(); }
    juce::String time() const { return time_.getText(); }
    juce::String folderShown() const { return folder_.getText(); }
    int osc() const { return osc_; }
    // The folder picked (none: the picker closed), and with `thenKeep` the take kept in it: the picker's answer
    void folderChosen(const juce::File& f, bool thenKeep);
    void refresh();
    void resized() override;

private:
    void makeButtons();
    void makeSwitches();
    void makeGain();
    void makeNames();
    void keep();
    void chooseFolder(bool thenKeep);
    juce::String says(PluginSampling::Phase now) const;
    VSynthEmuProcessor& processor_;
    int osc_ = 0;
    juce::String refusal_;   // a folder that wouldn't do, until the next press
    Card take_ { "RESAMPLE" }, settings_ { "SETTINGS" };
    std::array<juce::TextButton*, kButtons> buttons_ {};
    juce::Label line_, time_, typeName_, oscName_, folderName_, folder_;
    SamplingMeter meter_;
    std::unique_ptr<Ui::Segmented> types_, oscs_;
    Knob gain_;
    juce::TextButton choose_ { "Folder..." };
    std::unique_ptr<juce::FileChooser> chooser_;
};
