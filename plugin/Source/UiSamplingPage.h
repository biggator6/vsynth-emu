#pragma once
// D's SAMPLING page (v721; research/UI_DESIGN.md {#sampling-page}): the XT's SAMPLING screen.  The TAKE card: its
// buttons, the line saying what it does or waits for, the time and the sound's two levels with LEVEL's mark; the
// TEMPLATE card: the eight templates on its title line (v725, UiSamplingTemplates.h), a switch a row (Input Source, Sampling Type, Trigger Mode, the OSC a kept wave loads on with the folder
// it is kept in), and the knobs (Pre Gain, Trigger Level, Pre Trigger; v722); the PRE-EFFECT card (v724): its Type, the
// limiter's Ratio and the type's knobs; the METRONOME card (v723): Metro Type, Count In, Beat, its unit and Level, on
// the plugin's tempo (the cards' tables: UiSamplingCards.cpp).  All of it the processor's PluginSampling,
// read by refresh(), the editor's timer's; none of it a parameter.
#include "PluginProcessor.h"
#include "UiCard.h"
#include "UiSamplingCards.h"
#include "UiSamplingMeter.h"
#include "UiSamplingTemplates.h"
#include <array>
#include <functional>
#include <memory>

class SamplingPage : public juce::Component {
public:
    explicit SamplingPage(VSynthEmuProcessor& p);
    // The buttons in kButtonDefs' order, from the title line's right
    enum Button : size_t { kKeep, kCancel, kPreview, kStop, kStart, kArm, kButtons };
    juce::Button& button(Button b) { return *buttons_[b]; }
    // A setting's switch, or its knob
    Ui::Segmented& choice(PluginSampling::Setting s) { return rowsOf(s).choice(s); }
    juce::Slider& dial(PluginSampling::Setting s) { return rowsOf(s).dial(s); }
    SamplingMeter& meter() { return meter_; }
    SamplingTemplateBar& templates() { return *templates_; }
    juce::String said() const { return line_.getText(); }
    bool warns() const { return refused_; }
    juce::String time() const { return time_.getText(); }
    juce::String folderShown() const { return folder_.getText(); }
    int osc() const { return osc_; }
    // The folder picked (none: the picker closed), and with `thenKeep` the take kept in it: the picker's answer
    void folderChosen(const juce::File& f, bool thenKeep);
    void refresh();
    void resized() override;

private:
    void makeButtons();
    void makeCards();
    SamplingRows& rowsOf(PluginSampling::Setting s);
    void showSettings(bool rests);
    void keep();
    void chooseFolder(bool thenKeep);
    juce::String says(PluginSampling::Phase now) const;
    VSynthEmuProcessor& processor_;
    int osc_ = 0;
    void note(const juce::String& line, bool refused);
    // What came of a press, or why nothing did (a folder that wouldn't do), until the next one or the next phase
    juce::String note_;
    bool refused_ = false;
    PluginSampling::Phase notedIn_ = PluginSampling::Phase::off;
    Card take_ { "TAKE" };
    std::array<std::unique_ptr<Card>, kSamplingCards> cards_;
    std::array<juce::TextButton*, kButtons> buttons_ {};
    SamplingTemplateBar* templates_ = nullptr;   // the first card's
    juce::Label line_, time_, folder_;
    SamplingMeter meter_;
    std::array<SamplingRows*, kSamplingCards> rows_ {};   // the cards' bodies
    juce::TextButton choose_ { "Folder..." };
    std::unique_ptr<juce::FileChooser> chooser_;
};
