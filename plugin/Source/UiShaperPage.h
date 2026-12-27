#pragma once
// D's SHAPER page (v743; research/UI_DESIGN.md {#shaper-page}): the XT's Sound Shaper (Owner's Manual pp. 40, 41, 77,
// 78).  The TEMPLATE card: a group and its templates, one chosen loaded at once as the patch box loads a patch, what
// plays or why none can on its line, and, where the update's file isn't found, a button to choose it (d-92).  Under it
// the template's SWITCHES and KNOBS, the EFFECTS and the VIRTUAL PAD, on the plugin's own parameters.  A timer follows
// them while the page is drawn.
#include "PluginProcessor.h"
#include "PluginShaper.h"
#include "UiCard.h"
#include "UiShaperEffects.h"
#include "UiShaperPad.h"
#include "UiShowingTimer.h"
#include <memory>
#include <string>

class ControlGrid;

class ShaperPage : public juce::Component {
public:
    explicit ShaperPage(VSynthEmuProcessor& p);
    ~ShaperPage() override;
    ShaperPage(const ShaperPage&) = delete;
    ShaperPage& operator=(const ShaperPage&) = delete;

    juce::ComboBox& groups() { return groups_; }
    juce::ComboBox& templates() { return templates_; }
    juce::Button& chooser() { return choose_; }
    ShaperPadView& pad() { return *pad_; }
    juce::Button& padSwitch(int pad) { return *padSwitches_[static_cast<size_t>(pad)]; }
    ShaperEffects* effects() const { return effects_; }   // none before the library's there
    ControlGrid* knobs() const { return knobs_; }         // none with no template playing
    ControlGrid* switches() const { return switches_; }
    juce::String said() const { return line_.getText(); }
    void updateChosen(const juce::File& update);   // the file dialog's answer
    void refresh();
    void resized() override;

private:
    static constexpr int kFollowHz = 15;
    VSynthEmuProcessor& processor_;
    std::shared_ptr<const ShaperLibrary> library_;
    std::string why_;           // what's wrong, until the next choice
    juce::String shownFor_;     // what the controls were made for: the setup, and what the OSCs' waves make of it
    std::optional<ShaperPlace> shown_;
    Card template_ { "SOUND SHAPER" }, switchCard_ { "SWITCHES" }, knobCard_ { "KNOBS" }, effectCard_ { "EFFECTS" };
    Card padCard_ { "VIRTUAL PAD" };
    juce::Component* head_ = nullptr;   // the first card's title line, holding what follows
    juce::ComboBox groups_, templates_;
    juce::TextButton previous_ { "<" }, next_ { ">" }, choose_ { "Choose V-SynthXT.rom..." };
    juce::Label line_;
    ShaperEffects* effects_ = nullptr;   // the cards' bodies
    ShaperPadView* pad_ = nullptr;
    ControlGrid* knobs_ = nullptr;
    ControlGrid* switches_ = nullptr;
    std::array<juce::TextButton*, kXtShaperPads> padSwitches_ {};
    std::unique_ptr<juce::FileChooser> chooser_;
    void find();
    void fillTemplates(int group);
    void load(ShaperPlace at);
    void step(int by);
    void chooseUpdate();
    void showPlace();
    void showControls();
    ShaperKnobs named(const std::vector<XtShaperControl>& rows, const std::array<int, 2>* waveKinds) const;
    ShowingTimer follows_ { *this, kFollowHz, [this] { refresh(); } };   // last, so it stops before the rest go
};
