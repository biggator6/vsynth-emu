// VSynthEmuMsmGraphTest (MsmGraphTest.h; v742; research/UI_DESIGN.md {#msm-menu}): the MSM card's MENU, on a
// processor with rom.2 and its editor: each edit of the shown track's steps, the presets drawn and set, a graph
// copied from a track and from a patch's file, and one that can't be read said.  The operations against rom.2
// are xt_msm's; what they should make here is written out from the manual's p. 84.
#include "MsmGraphTest.h"
#include "TestMain.h"
#include "../Source/PluginFactoryBank.h"
#include "../Source/PluginProject.h"
#include "../Source/XtFiles.h"
#include <algorithm>

namespace {
constexpr int kEndPoint = 4;   // among a track's settings

void theEdits(const MsmCard& c) {
    const int track = c.view.shown();
    const std::vector<std::pair<juce::String, Graph>> edits = {
        { "Reset Value", {} },
        { "Invert Value", { 63, -5, -12, 7, 0, -31, -63, 40, -9, -1, 2, -3, -50, 51, -22, -17 } },
        { "Reverse Value", { 17, 22, -51, 50, 3, -2, 1, 9, -40, 63, 31, 0, -7, 12, 5, -63 } },
        { "Shift Value R", { 17, -63, 5, 12, -7, 0, 31, 63, -40, 9, 1, -2, 3, 50, -51, 22 } },
        { "Shift Value L", { 5, 12, -7, 0, 31, 63, -40, 9, 1, -2, 3, 50, -51, 22, 17, -63 } },
    };
    // The End Point doesn't bound them [FW]
    withParams(c.p, { { msmParamId(msmTrackFwId(track, kEndPoint)), 3.0f } }, [&] {
        for (const auto& [name, want] : edits) {
            c.put(track, kDrawnGraph);
            c.makes({ name }, want);
        }
    });
}

// Each preset as the menu draws it
std::vector<juce::Image> drawnPresets(const MsmCard& c) {
    std::vector<juce::Image> drawn;
    const auto preset = itemAt(c.view.graphMenu(), { "Preset" });
    if (!preset || !preset->subMenu) return drawn;
    for (juce::PopupMenu::MenuItemIterator it(*preset->subMenu); it.next();) {
        auto* pick = it.getItem().customComponent.get();
        if (pick == nullptr) continue;
        int w = 0, h = 0;
        pick->getIdealSize(w, h);
        pick->setLookAndFeel(&c.view.getLookAndFeel());
        pick->setSize(w, h);
        drawn.push_back(pick->createComponentSnapshot(pick->getLocalBounds()));
        pick->setLookAndFeel(nullptr);
    }
    return drawn;
}

// The drawings one under another, for a look
void picture(const std::vector<juce::Image>& drawn, const juce::File& file) {
    const int w = drawn.front().getWidth(), h = drawn.front().getHeight();
    juce::Image all(juce::Image::RGB, w, h * (int)drawn.size(), true);
    juce::Graphics g(all);
    for (int n = 0; n < (int)drawn.size(); ++n) g.drawImageAt(drawn[(size_t)n], 0, n * h);
    juce::FileOutputStream out(file);
    juce::PNGImageFormat().writeImageToStream(all, out);
}

void thePresets(const MsmCard& c, const juce::String& shots) {
    const std::vector<juce::Image> drawn = drawnPresets(c);
    c.check(drawn.size() == kXtMsmPresetGraphs, "sixteen presets, each drawn");
    if (shots.isNotEmpty() && !drawn.empty())
        picture(drawn, juce::File::getCurrentWorkingDirectory().getChildFile(shots + "/msm-presets.png"));
    using Pixels = juce::Image::BitmapData;
    for (int n = 1; n < (int)drawn.size(); ++n) {
        // less its name, which tells any two apart
        const auto graph = drawn.front().getBounds().withLeft(drawn.front().getWidth() / 2);
        const juce::Image was = drawn[(size_t)n - 1].getClippedImage(graph).createCopy();
        const juce::Image is = drawn[(size_t)n].getClippedImage(graph).createCopy();
        const Pixels a(was, Pixels::readOnly), b(is, Pixels::readOnly);
        const bool same = std::equal(a.data, a.data + a.size, b.data, b.data + b.size);
        c.check(same == (xtMsmPresetGraph(n) == xtMsmPresetGraph(n - 1)),
                "preset " + std::to_string(n + 1) + " drawn as its own graph");
    }
    c.put(c.view.shown(), kDrawnGraph);
    c.makes({ "Preset", "Preset 2" }, xtMsmPresetGraph(1));
    c.makes({ "Preset", "Preset 16" }, xtMsmPresetGraph(kXtMsmPresetGraphs - 1));
}

Graph storedGraph(const juce::File& file, int track) {
    const auto bytes = fileBytesOf(file);
    XtPatchFile patch;
    Graph g {};
    if (bytes && xtPatchRead(bytes->data(), bytes->size(), patch))
        for (int s = 0; s < kXtMsmGraphSteps; ++s)
            g[(size_t)s] = xtPatchValue(patch.store, msmTrackFwId(track, MsmTrack::kSettings + s));
    return g;
}

// A patch whose file has gone since the menu opened
void aPatchGone(const MsmCard& c, const juce::File& patch, const juce::StringArray& path) {
    const auto item = itemAt(c.view.graphMenu(), path);
    const juce::File kept = patch.getSiblingFile("kept.away");
    std::string said;
    const auto refused = c.view.refused;
    c.view.refused = [&said](const juce::String&, const std::string& why) { said = why; };
    const auto was = c.all();
    c.check(item && patch.moveFileTo(kept), "a patch moved away");
    if (item && item->action) item->action();
    c.check(!said.empty() && c.all() == was, "a patch that can't be read is said, and changes nothing");
    c.check(kept.moveFileTo(patch), "and put back");
    c.view.refused = refused;
}

void theCopies(const MsmCard& c) {
    const int to = c.view.shown(), from = (to + 1) % MsmView::kTracks;
    const auto fromTrack = [](int t) { return "From track " + juce::String(t + 1); };
    const auto own = itemAt(c.view.graphMenu(), { "Copy Graph", fromTrack(to) });
    c.check(own && !own->isEnabled, "a track isn't offered to itself");
    c.put(from, kDrawnGraph);
    c.put(to, {});
    c.makes({ "Copy Graph", fromTrack(from) }, kDrawnGraph);

    // The factory project's, none being browsed: a patch with a graph on that track alone
    const ProjectPatches bank = browsedProject(PluginMode::vsynth, {});
    const auto* patch = std::ranges::find_if(bank.patches, [&](const juce::File& f) {
        const Graph g = storedGraph(f, from);
        return g != Graph {} && g != storedGraph(f, to);
    });
    if (patch == bank.patches.end()) return c.check(false, "a factory patch with a graph on that track");
    const juce::StringArray path { "Copy Graph", "From a patch of", patch->getFileNameWithoutExtension(),
                                   "Track " + juce::String(from + 1) };
    c.makes(path, storedGraph(*patch, from));
    aPatchGone(c, *patch, path);
}

void whereItIs(const MsmCard& c) {
    juce::TextButton& button = c.view.menuButton();
    const auto at = c.ed.drawing().getLocalPoint(&button, button.getLocalBounds().getCentre());
    c.check(c.ed.drawing().getComponentAt(at) == &button, "MENU is where it is drawn");
    for (juce::Component* other : button.getParentComponent()->getChildren())
        c.check(other == &button || !other->isVisible() || !other->getBounds().intersects(button.getBounds()),
                "MENU over nothing");
}

int msmGraphTest(const juce::File& rom, const juce::File&, const juce::StringArray& rest) {
    TestChecks check { "msm-graph" };
    VSynthEmuProcessor p(PluginMode::vsynth);
    LayoutCheck l(p);
    auto& ed = dynamic_cast<SynthEditor&>(*l.ed);
    l.root = &ed.drawing();
    auto* page = dynamic_cast<ModulationPage*>(ed.pageView(Blocks::kModulationPage));
    check(page != nullptr, "the MODULATION page");
    if (page == nullptr) return check.summary();
    ed.showPage(Blocks::kModulationPage);
    const auto preset = itemAt(page->msm().graphMenu(), { "Preset" });
    check(preset && !preset->isEnabled, "with no firmware the presets are greyed");
    std::string why;
    check(p.setRomFile(rom), "the ROM should load");
    check(writeFactoryBank(PluginMode::vsynth, &why), "the factory project: " + why);
    const MsmCard c { p, check, ed, page->msm() };
    whereItIs(c);
    c.view.showTrack(MsmView::kTracks - 2);   // neither the first, as the card opens, nor the last
    theEdits(c);
    thePresets(c, rest[0]);   // with a folder, drawn into it
    theCopies(c);
    strokeChecks(c);
    return check.summary();
}
} // namespace

int main(int argc, char** argv) {
    return testMain(argc, argv, "msm-graph", msmGraphTest);
}
