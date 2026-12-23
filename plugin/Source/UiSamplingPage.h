#pragma once
// D's SAMPLING page (v721; research/UI_DESIGN.md {#sampling-page}): the XT's SAMPLING screen.  The TAKE card: its
// buttons, the line saying what it does or waits for, the time and the sound's two levels with LEVEL's mark; the
// SETTINGS card: a switch a row (Input Source, Sampling Type, Trigger Mode, the OSC a kept wave loads on), the folder
// it is kept in, and the knobs (Pre Gain, Trigger Level, Pre Trigger; v722).  All of it the processor's PluginSampling,
// read by refresh(), the editor's timer's; none of it a parameter.
#include "PluginProcessor.h"
#include "UiCard.h"
#include "UiKnob.h"
#include "UiParts.h"
#include "UiSamplingMeter.h"
#include <array>
#include <functional>
#include <memory>

class SamplingPage : public juce::Component {
public:
    explicit SamplingPage(VSynthEmuProcessor& p);
    // The buttons in kButtonDefs' order, from the title line's right
    enum Button : size_t { kKeep, kCancel, kPreview, kStop, kStart, kArm, kButtons };
    juce::Button& button(Button b) { return *buttons_[b]; }
    // The switches and knobs in kSwitchDefs' and kKnobDefs' order, each a setting's
    enum Switch : size_t { kSourceRow, kTypeRow, kTriggerRow, kSwitches };
    enum Dial : size_t { kGainDial, kLevelDial, kPreTriggerDial, kDials };
    Ui::Segmented& choice(Switch s) { return *switches_[s]; }
    juce::Slider& dial(Dial d) { return knobs_[d]->dial(); }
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
    std::unique_ptr<Ui::Segmented> made(const juce::StringArray& names, int group, std::function<void(int)> chosen);
    void makeSwitches();
    void makeKnobs();
    void makeNames();
    void showSettings(bool rests);
    void keep();
    void chooseFolder(bool thenKeep);
    juce::String says(PluginSampling::Phase now) const;
    VSynthEmuProcessor& processor_;
    int osc_ = 0;
    juce::String refusal_;   // a folder that wouldn't do, until the next press
    Card take_ { "TAKE" }, settings_ { "SETTINGS" };
    std::array<juce::TextButton*, kButtons> buttons_ {};
    juce::Label line_, time_, folder_;
    std::array<juce::Label, kSwitches + 2> names_;   // the switches', then Load on's and Keep in's
    SamplingMeter meter_;
    std::array<std::unique_ptr<Ui::Segmented>, kSwitches> switches_;
    std::unique_ptr<Ui::Segmented> oscs_;
    std::array<std::unique_ptr<Knob>, kDials> knobs_;
    juce::TextButton choose_ { "Folder..." };
    std::unique_ptr<juce::FileChooser> chooser_;
};
