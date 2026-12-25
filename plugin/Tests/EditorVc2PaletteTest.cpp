// VSynthEmuEditorTest's checks of the PATCH PALETTE (UiVc2Palette.h; v814): opened by the header's button in the drawing;
// a bank of eight shown by its button, each line its patch and mic setting; Set keeping the patch playing and the mic
// setting that's on; a click loading a patch and putting its mic setting on; a line whose patch isn't there, one whose
// file doesn't load and Set with no file each said; and a project's read.
#include "EditorTest.h"
#include "TestBrowsed.h"
#include "TestSnapshot.h"
#include "../Source/PluginProject.h"
#include "../Source/UiHeader.h"
#include "../Source/UiVc2Palette.h"
#include <vector>

namespace {
constexpr size_t kBank = 2, kLine = 5, kEntry = kBank * kVc2PaletteNumbers + kLine;
constexpr int kMicOn = 3, kMicSet = 6;

struct PaletteShown {
    Vc2PaletteCard& card;
    VSynthEmuProcessor& p;
    TestChecks& check;
    std::vector<juce::File>& loaded;
    bool& loads;

    PluginVc2Palette& palette() const { return p.vc2Play().palette(); }
    int micOn() const { return p.vc2Play().mics().now().at + 1; }
    juce::String patchText(size_t n) const { return card.line(n).patch.getButtonText(); }
    void says(const juce::String& want, const std::string& after) const {
        const juce::String is = card.said();
        check(want.isEmpty() ? is.isEmpty() : is.contains(want),
              after + " the card should say \"" + want.toStdString() + "\", not \"" + is.toStdString() + "\"");
    }
};

void banksShown(const PaletteShown& c) {
    const PluginVc2Palette::Favourites all = c.palette().now().all;
    bool alike = true;
    for (size_t bank = 0; bank < kVc2PaletteBanks; ++bank) {
        c.card.bankButton(bank).onClick();
        for (size_t n = 0; n < kVc2PaletteNumbers; ++n) {
            const auto& f = all[bank * kVc2PaletteNumbers + n];
            alike = alike && c.patchText(n) == PluginVc2Palette::there(f.patch).getFileNameWithoutExtension()
                    && c.card.line(n).mic.getSelectedId() == f.mic;
        }
    }
    c.check(alike, "each bank's button should show its eight patches and their mic settings");
}

void kept(const PaletteShown& c, const juce::File& patch) {
    c.card.bankButton(kBank).onClick();
    c.p.vc2Play().mics().choose(kMicOn - 1);
    c.card.line(kLine).set.onClick();
    c.check(c.palette().now().all[kEntry] == PluginVc2Palette::Favourite { patch, kMicOn },
            "Set should keep the patch playing and the mic setting that's on");
    c.check(c.patchText(kLine) == "001" && c.card.line(kLine).patch.getToggleState(), "and its line show it as on");
    c.card.line(kLine).mic.setSelectedId(kMicSet, juce::sendNotificationSync);
    c.check(c.palette().now().all[kEntry].mic == kMicSet, "a line's mic setting should be the entry's");
}

void recalled(const PaletteShown& c, const juce::File& patch) {
    c.card.line(kLine).patch.onClick();
    c.check(c.loaded == std::vector { patch } && c.micOn() == kMicSet,
            "a click should load the patch and put its mic setting on");
    c.says({}, "a patch loaded,");
    c.p.vc2Play().mics().choose(kMicOn - 1);
    c.loads = false;
    c.card.line(kLine).patch.onClick();
    c.says("doesn't load", "a file that won't load,");
    c.check(c.micOn() == kMicOn, "and leave the mic setting that's on");
    c.loads = true;
}

void nothingThere(const PaletteShown& c, const juce::File& patch) {
    c.palette().put(kEntry, { patch.getSiblingFile("009 Gone.p02"), kMicSet });
    c.card.refresh();
    c.check(c.patchText(kLine).contains("not there"), "a line whose patch isn't there should say so");
    const size_t before = c.loaded.size();
    c.card.line(kLine).patch.onClick();
    c.says("isn't there", "one whose patch isn't there,");
    c.check(c.loaded.size() == before && c.micOn() == kMicOn, "and load nothing");
    c.palette().put(kEntry, {});
    c.card.refresh();
    c.check(!c.card.line(kLine).patch.isEnabled(), "an empty line should have nothing to load");
}

void setWithNoFile(const PaletteShown& c) {
    const juce::Identifier key = modePatches(PluginMode::vc2).browsedKey;
    const juce::var was = c.p.apvts.state[key];
    c.p.apvts.state.removeProperty(key, nullptr);
    const auto all = c.palette().now().all;
    c.card.line(kLine).set.onClick();
    c.says("save it first", "Set with no patch's file,");
    c.check(c.palette().now().all == all, "and keep nothing");
    c.p.apvts.state.setProperty(key, was, nullptr);
}

void projectsRead(const PaletteShown& c, const juce::File& project) {
    std::string why;
    const juce::File patch = project.getChildFile("Patch").getChildFile("002 Mine.p02");   // by its slot, as the XT's
    c.check(patch.create().wasOk(), "the card's project should have a second patch");
    c.check(!c.card.readProject(&why) && !why.empty(), "a project with no palette should be said");
    int left = 0;
    c.palette().put(kEntry, { patch, kMicSet });
    const bool written = c.palette().writeProject(project, patch.getParentDirectory(), left, &why);
    c.check(written, "the card's project should be given the palette: " + why);
    c.palette().put(kEntry, {});
    const bool read = c.card.readProject(&why);
    c.check(read && c.patchText(kLine) == "002 Mine", "the browsed project's palette should read: " + why);
}

// The window at the header's button, in the drawing, closed as the patch box closes it
void opened(SynthEditor& ed, const juce::File& pictures, TestChecks& check) {
    const auto headers = LayoutCheck::allOf<Header>(ed);
    if (headers.size() != 1) return check(false, "the editor should have its header");
    headers.front()->paletteButton().onClick();
    const auto cards = LayoutCheck::allOf<Vc2PaletteCard>(ed);
    check(cards.size() == 1, "the header's PALETTE should open the palette in the drawing");
    if (cards.size() != 1) return;
    if (pictures != juce::File()) check(writeSnapshot(ed, pictures.getChildFile("vc2-palette.png")), "no picture");
    cards.front()->leave();
}
} // namespace

void vc2PaletteCardChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& work, const juce::File& pictures,
                          TestChecks& check) {
    PluginVc2Palette& palette = p.vc2Play().palette();
    PluginVc2Mics& mics = p.vc2Play().mics();
    mics.begin();
    palette.begin();
    juce::ValueTree had("S");
    palette.toState(had);
    mics.toState(had);
    opened(ed, pictures, check);
    {
        const juce::File project = work.getChildFile("PaletteCard.vc2");
        const juce::File patch = project.getChildFile("Patch").getChildFile("001.p02");
        const TestBrowsed browsed(p, project, check);
        std::vector<juce::File> loaded;
        bool loads = true;
        Vc2PaletteCard card(p, [&loaded, &loads](const juce::File& f) {
            if (loads) loaded.push_back(f);
            return loads;
        });
        const PaletteShown c { card, p, check, loaded, loads };
        banksShown(c);
        kept(c, patch);
        recalled(c, patch);
        nothingThere(c, patch);
        setWithNoFile(c);
        projectsRead(c, project);
    }
    palette.fromState(had);
    mics.fromState(had);
}
