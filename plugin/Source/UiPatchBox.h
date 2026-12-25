#pragma once
// D's patch box (research/UI_DESIGN.md, "The patch box"; moved out of the header as it stood in v601, the header laying
// it out): the patch's name, under it what the patch asks for that isn't here, Browse… to load a patch or (v601) a
// project; and the patch's project to browse (v601, the user's choice of 2026-11-24): ◀ and ▶ load the previous and next
// of its patches, a click on the name opens a menu of them all, the project's name over them; and (v602) Save…, Save over
// its file or Save As (UiPatchSave.h); and (v473) INIT, a menu under the XT's own words, INITIALIZE PATCH, whose Execute
// runs the V-Synth's PATCH Init.  Each mode's patches are a row of one table (kPatchKinds: its name and note, its save
// and its init, no init for the VC-2's, v474; from v659 its file type and where the session keeps the patch browsed are
// PluginProject.h's modePatches, its load browsePatch).  With no patch browsed (v659), the mode's factory bank is listed
// (PluginFactoryBank.h): ◀ grey, ▶ and the menu load from its first.
#include "PluginMode.h"
#include "PluginProcessor.h"
#include "PluginProject.h"
#include "PluginVc2Manage.h"
#include "UiPatchSave.h"
#include "UiVc2Palette.h"
#include <memory>

class PatchBox : public juce::Component {
public:
    explicit PatchBox(VSynthEmuProcessor& p);
    ~PatchBox() override;   // v804: a Compare under way ends, the edit back
    // What Save…'s menu offers, for the patch as it is now (v804: apart from the menu, a test's way in)
    PatchSaving saving();
    void setMode(PluginMode mode);
    // The name, the note, the project and the arrows as they are now (the header's refresh, the editor's timer)
    void refresh();
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent&) override;   // on the name: the project's menu
    // INIT's menu chose Execute: the mode's PATCH Init, a failure said (v473; a test's way in)
    void initialize();
    void openPalette(juce::Component& at);   // v814: the VC-2's PATCH PALETTE, in a window at a control of the header's

private:
    VSynthEmuProcessor& processor_;
    PluginMode mode_ = PluginMode::vsynth;
    juce::Label patchName_, patchNote_, projectLine_;
    bool noted_ = false, listed_ = false;   // a note under the name, a project to browse: as it was laid out
    juce::TextButton browse_ { "Browse..." }, save_ { "Save..." }, init_ { "INIT" };
    juce::ArrowButton prev_, next_;
    std::unique_ptr<juce::FileChooser> chooser_;
    juce::Rectangle<int> menuMark_;   // the name's menu mark, drawn
    juce::File browsed_;              // the patch the session says was browsed, as last followed
    int saves_ = 0;                   // the LIBRARY page's Saves, as last followed (v613: its project listed again)
    ProjectPatches project_;          // and its project
    Vc2Compare compare_;              // v804: the VC-2's Compare
    void managed();                   // v804: what plays or the project's files changed from the menu
    void followBrowsed();
    bool load(const juce::File& patch);   // false for one that won't
    juce::Component::SafePointer<Vc2PaletteCard> palette_;   // v814: the one open
    void step(int by);
    void showMenu();
    void choose();
    void save();      // Save… (v602)
    void askInit();   // INIT's menu (v473)
};
