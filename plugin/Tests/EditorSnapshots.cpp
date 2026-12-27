// VSynthEmuEditorTest's pictures, with a folder (out of EditorTest.cpp in v720, which was at its limit): each page and
// block of either mode's editor, the lower panel's views, the Structure's flow, and the pages and blocks in each skin
#include "EditorTest.h"
#include "TestSnapshot.h"
#include "../Source/UiBlocks.h"
#include "../Source/UiPatchRandom.h"
#include "../Source/UiSkin.h"
#include <array>
#include <functional>

namespace {

// A mode's pages, then SYNTH with each block selected, each drawn by `shoot` under a name with the mode's prefix
template <size_t N>
void eachPageAndBlock(SynthEditor& ed, const std::array<const char*, N>& pages, const juce::String& prefix,
                      const std::function<void(const juce::String&)>& shoot) {
    for (int page = 0; page < (int)N; ++page) {
        ed.showPage(page);
        shoot(prefix + "page-" + pages[(size_t)page]);
    }
    ed.showPage(Blocks::kSynthPage);
    for (int block = 0; block < Blocks::kCount; ++block) {
        ed.select(block);
        shoot(prefix + "synth-block" + juce::String(block));
    }
}

}

// Each page, and SYNTH with each block selected, into a folder; then the VC-2's editor's (v453; v499 its own), and both
// again in each skin but the first (v720), the skin's id before the name
void snapshots(SynthEditor& ed, SynthEditor& vc2, VSynthEmuProcessor& p, const juce::File& dir, TestChecks& check) {
    check(dir.createDirectory().wasOk(), "can't make " + dir.getFullPathName().toStdString());
    const auto shooter = [&](SynthEditor& of) {
        return [&](const juce::String& name) {
            check(writeSnapshot(of, dir.getChildFile(name + ".png")), "can't write " + name.toStdString());
        };
    };
    const auto shoot = shooter(ed);
    eachPageAndBlock(ed, Blocks::kPages, {}, shoot);
    eachPageAndBlock(vc2, Blocks::kVc2Pages, "vc2-", shooter(vc2));
    ed.select(Blocks::kFirstSelected);
    const juce::StringArray views = ed.lower().list().names();
    for (int v = 0; v < views.size(); ++v) {
        ed.lower().showView((LowerPanel::View)v);
        shoot("synth-view-" + views[v]);
    }
    ed.lower().showView(LowerPanel::View::selected);
    structureFlowSnapshots(ed, p, dir, check);   // v695
    PatchRandomView random(p, {});   // v740
    random.setLookAndFeel(&ed.getLookAndFeel());
    check(writeSnapshot(random, dir.getChildFile("randomize.png")), "can't write randomize");
    random.setLookAndFeel(nullptr);
    for (const Skins::Skin& skin : Skins::all().subspan(1)) {
        Skins::wear(skin);
        const juce::String prefix = juce::String(skin.id) + "-";
        ed.refresh();   // its timer's: made again in the skin worn
        eachPageAndBlock(ed, Blocks::kPages, prefix, shoot);
        vc2.refresh();
        eachPageAndBlock(vc2, Blocks::kVc2Pages, prefix + "vc2-", shooter(vc2));
    }
    Skins::wear(Skins::all().front());
    ed.refresh();
    vc2.refresh();
}
