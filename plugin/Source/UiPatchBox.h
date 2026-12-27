#pragma once
// D's patch box (research/UI_DESIGN.md, "The patch box"; moved out of the header as it stood in v601, the header laying
// it out): the patch's name, under it what the patch asks for that isn't here, Browse… to load a patch or (v601) a
// project; and the patch's project to browse (v601, the user's choice of 2026-11-24): ◀ and ▶ load the previous and next
// of its patches, a click on the name opens a menu of them all, the project's name over them; and (v602) Save…, Save over
// its file or Save As (UiPatchSave.h); and (v473) INIT, a menu under the XT's own words, INITIALIZE PATCH, whose Execute
// runs the V-Synth's PATCH Init.  Each mode's patches are a row of one table (kPatchKinds: its name and note, its save
// and its init, no init for the VC-2's, v474; from v659 its file type and where the session keeps the patch browsed are
// PluginProject.h's modePatches, its load browsePatch).  With no patch browsed (v659), the mode's factory bank is listed
// (PluginFactoryBank.h): ◀ grey, ▶ and the menu load from its first.  And (v732) the V-Synth's PATCH / RHYTHM switch
// (UiRhythmSwitch.h): in Rhythm mode the arrows and the menu are the project's four kits (UiPatchList.h),
// and (v735, UiPatchBoxKit.cpp) Save… writes the kit whole, to its number or another, INIT is the XT's RHYTHM
// Init, and the menu has the kit's Name… and Delete.  The V-Synth's menu opens with Copy… (v736): PATCH Copy or, for a
// kit, RHYTHM Copy; and (v738, UiPatchBoxMenu.cpp) the patch's Category and the category browsed by.
#include "PluginMode.h"
#include "PluginProcessor.h"
#include "PluginKitTools.h"
#include "PluginProject.h"
#include "PluginVc2Manage.h"
#include "UiPatchSave.h"
#include "UiVc2Palette.h"
#include "UiAsk.h"
#include "UiPatchList.h"
#include "UiPatchSave.h"
#include "UiRhythmSwitch.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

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
    // The switch's choice, as its click makes it (v732): into Rhythm mode or out, a failure said
    void setRhythm(bool rhythm);
    // The kit's tools (UiPatchBoxKit.cpp, v735): Save…'s kits, the name typed over the box's, the menu's deletes
    std::vector<SaveChoice> kitSaves();
    std::vector<SaveChoice> kitDeletes();
    void beginNaming();
    void openCopy();   // the menu's Copy... (v736, UiPatchCopy.h)
    void openRandom();   // and its Randomize... (v740, UiPatchRandom.h)
    // The menu's Category and Browse category (v738): the playing patch given one; one's patches alone browsed, or all
    void giveCategory(int category);
    void showCategory(std::optional<int> category);
    void compare();   // Compare's press (v739, UiPatchCompare.cpp): on, or off again
    void followSaved(const juce::File& file);   // the file a save wrote browsed, its project listed again (v738)
    juce::PopupMenu projectMenu();   // what a click on the name opens, a patch or a kit by its place from 1
    Ui::Ask ask = Ui::askByAlert;     // a check answers itself, and keeps what a delete takes
    KitDiscard discard = toTrash;

private:
    static constexpr const char* kNotLoaded = "Not loaded";
    VSynthEmuProcessor& processor_;
    PluginMode mode_ = PluginMode::vsynth;
    juce::Label patchName_, patchNote_, projectLine_;
    bool noted_ = false, listed_ = false;   // a note under the name, a project to browse: as it was laid out
    juce::TextButton browse_ { "Browse..." }, save_ { "Save..." }, init_ { "INIT" }, compare_ { "Compare" };
    juce::ArrowButton prev_, next_;
    std::unique_ptr<juce::FileChooser> chooser_;
    juce::Rectangle<int> menuMark_;   // the name's menu mark, drawn
    juce::File browsed_;              // the patch the session says was browsed, as last followed
    int saves_ = 0;                   // the LIBRARY page's Saves, as last followed (v613: its project listed again)
    ListedProject project_;           // and its project
    Vc2Compare vc2Compare_;            // v804: the VC-2's Compare
    void managed();                   // v804: what plays or the project's files changed from the menu
    Ui::Renamer renamer_;             // v735: the kit's name, over the name while it's typed
    RhythmSwitch rhythm_;             // v732: the V-Synth's; the VC-2's box says PATCH in its place
    bool rhythm() const;              // whether a kit plays
    void said(bool done, const juce::String& title, const std::string& why);   // a failure in a box; the box as it is now
    void followBrowsed();
    bool load(const juce::File& patch);   // false for one that won't
    juce::Component::SafePointer<Vc2PaletteCard> palette_;   // v814: the one open
    void kitsChanged(bool done, const juce::String& title, const std::string& why);
    void askThen(const juce::String& question, const juce::String& yes, std::function<void(PatchBox&)> act);
    using KitChoice = std::function<SaveChoice(int kit, const juce::String& name)>;
    std::vector<SaveChoice> forEachKit(const KitChoice& choice);
    void saveKitAs(int kit);
    void deleteKit(int kit);
    void nameKit(const juce::String& name);
    void addKitTools(juce::PopupMenu& menu);
    void addCopy(juce::PopupMenu& menu);
    void addCategories(juce::PopupMenu& menu);
    void step(int by);
    void showMenu();
    void choose();
    void save();      // Save… (v602)
    void showCompare();                  // the button as Compare is (v739)
    juce::String compareLine() const;    // and what the line under the name says of it, empty while it's off
    void askInit();   // INIT's menu (v473)
};
