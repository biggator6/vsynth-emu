#pragma once
// D, the plugin's editor from v196 (research/UI_DESIGN.md; UI steps 1 to 5): drawn at Look::width x Look::height and
// scaled whole, its aspect kept; the header, the page bar, on SYNTH the signal path, the rack and the lower panel, on
// each other page its own (UiPages.h), and the footer.  In the VC-2 mode (v453; research/UI_DESIGN_VC2.md) the pages
// under the page bar are the VC-2's (Vc2SynthPage, UiVc2Pages.h).  From v499 the mode is the processor's, the build's
// (PluginMode.h), and the editor makes that mode's pages and panels alone; the header's switch (d-15) is gone.
// VSynthEmuEditorTest draws and checks it in each mode.
#include "PluginMode.h"
#include "PluginProcessor.h"
#include "UiBlocks.h"
#include "UiFooter.h"
#include "UiHeader.h"
#include "UiLook.h"
#include "UiLowerPanel.h"
#include "UiMidiLearn.h"
#include "UiModRings.h"
#include "UiPageBar.h"
#include "UiPath.h"
#include "UiRack.h"
#include "UiVc2SynthPage.h"
#include <array>
#include <memory>

class SynthEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit SynthEditor(VSynthEmuProcessor& p);
    ~SynthEditor() override;

    void showPage(int page);
    void showEffect(int effect);   // the FX page at an effect's own page, as a click on it on the path
    int page() const { return pageBar_->chosen(); }
    void select(int block);
    int selected() const { return vc2() ? vc2Synth_->selected() : path_->selected(); }
    LowerPanel& lower() { return *lower_; }   // the V-Synth's; the VC-2's is vc2Synth().lower()
    juce::Component* pageView(int page);     // the mode's page; none for SYNTH
    juce::Component& drawing() { return drawing_; }   // what the window scales; the checks walk it
    void refresh() { timerCallback(); }   // what the timer shows, now: the checks', which run no message loop (v684)
    float scale() const { return (float)getWidth() / (float)Look::width; }
    // The footer's keyboard shown, or folded away with the window shorter by its height at the scale it is drawn (v201,
    // the user's choice); kept in the session's state, so the editor opens as it was left
    void showKeyboard(bool shown);
    bool keyboardShown() const { return footer_->isVisible(); }
    // The window at a scale of the drawing (v719), and an item of the View menu done: a size, or a skin (v720)
    void setScale(float scale);
    void chooseView(int item);
    static constexpr const char* kKeyboardShown = "keyboardShown";   // the state's property
    // The mode, the processor's (v499): its pages under the page bar, the header's and the footer's for it
    PluginMode mode() const { return mode_; }
    bool vc2() const { return mode_ == PluginMode::vc2; }
    Vc2SynthPage& vc2Synth() { return *vc2Synth_; }   // the VC-2's alone
    MidiLearn::Menus& learnMenus() { return learnMenus_; }   // v463: MIDI learn's, on every control under the editor
    void showRings() { rings_.show(drawing_); }   // v464: what the timer does for the knobs' rings, a test's at once

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    VSynthEmuProcessor& processor_;
    MidiLearn::Menus learnMenus_ { processor_ };
    ModRings rings_ { processor_ };   // v464: the knobs' modulation rings, on the timer
    Look::Feel feel_;
    juce::Component drawing_;
    std::unique_ptr<Header> header_;
    std::unique_ptr<PageBar> pageBar_;
    std::unique_ptr<PathBar> path_;   // the V-Synth's SYNTH page: path, rack and lower panel (v499: its mode's alone)
    std::unique_ptr<Rack> rack_;
    std::unique_ptr<LowerPanel> lower_;
    std::unique_ptr<Footer> footer_;
    std::array<std::unique_ptr<juce::Component>, Blocks::kPages.size()> pages_;
    std::unique_ptr<Vc2SynthPage> vc2Synth_;
    std::array<std::unique_ptr<juce::Component>, Blocks::kVc2Pages.size()> vc2Pages_;
    const PluginMode mode_;
    float opened_ = 1.0f;   // v719: the scale it opened at, kept for every project as it closes if it has moved
    juce::Rectangle<int> pageArea() const;
    const Skins::Skin* skin_ = nullptr;   // v720: the skin the drawing was made in
    void showViewMenu();
    void makeDrawing();
    void wearSkin();
    void makeVsynth();
    void makeVc2();
    void timerCallback() override;
    void refreshVc2Page();   // v809
    void showZone();   // v684: the page bar's selector on the panel's zone, free or not, the V-Synth mode's
};
