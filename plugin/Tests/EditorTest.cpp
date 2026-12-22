// VSynthEmuEditorTest <rom.2.bin> [snapshot folder | list]: the plugin's editor, D (research/UI_DESIGN.md), drawn and
// checked; from v196 in TEST_UI_LAYOUT's place.  At its smallest, default and largest sizes its drawing fills the
// window, scaled whole; on each page, and on SYNTH with each block selected, no control is outside its parent, over
// another, without a size or cut short (LayoutCheck), and every control moved sets a parameter.  A press on each page's
// name opens it, on each block selects it, on an effect opens FX; the header's build and buttons, and a patch's note.
// The rack's checks (EditorRackTest.cpp), the lower panel's (EditorLowerTest.cpp) and the pages'
// (EditorPagesTest.cpp).  With a folder: each page, SYNTH with each block selected, and each of the lower panel's views,
// drawn into it; with "list", the parameters no control reaches.  Exit 0 if every check holds.
#include "EditorTest.h"
#include "LayoutCheck.h"
#include "TestChecks.h"
#include "TestMain.h"
#include "TestControls.h"
#include "TestNote.h"
#include "TestSnapshot.h"
#include "../Source/PluginParamIds.h"
#include "../Source/PluginVc2Params.h"
#include "../Source/UiBlocks.h"
#include "../Source/UiEditor.h"
#include "../Source/XtBuildId.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace {
constexpr int kNoteBlock = 512, kNoteBlocks = 8;   // a note played after the other mode's session (v499)

// The drawing filling the window, scaled whole, at each size the window takes
void sizes(LayoutCheck& l, SynthEditor& ed, TestChecks& check) {
    const juce::ComponentBoundsConstrainer* limits = ed.getConstrainer();
    const juce::Point<int> at[] = { { limits->getMinimumWidth(), limits->getMinimumHeight() },
                                    { Look::width, Look::height },
                                    { limits->getMaximumWidth(), limits->getMaximumHeight() } };
    for (const auto& size : at) {
        ed.setSize(size.x, size.y);
        const juce::String where = juce::String(size.x) + "x" + juce::String(size.y);
        const juce::Rectangle<int> drawn = ed.drawing().getBoundsInParent();
        check(std::abs(drawn.getWidth() - ed.getWidth()) <= 1 && std::abs(drawn.getHeight() - ed.getHeight()) <= 1,
              (where + ": the drawing is " + drawn.toString()).toStdString());
        l.check(where);
    }
    ed.setSize(Look::width, Look::height);
}

// Each page, then SYNTH with each block selected: the layout's checks, and every control moved
void pagesAndBlocks(LayoutCheck& l, SynthEditor& ed) {
    for (int page = 0; page < (int)Blocks::kPages.size(); ++page) {
        ed.showPage(page);
        l.check(Blocks::kPages[(size_t)page]);
        l.moveAll(Blocks::kPages[(size_t)page]);
    }
    ed.showPage(Blocks::kSynthPage);
    for (int block = 0; block < Blocks::kCount; ++block) {
        ed.select(block);
        l.check("SYNTH, block " + juce::String(block));
    }
}

// The route each press takes: a page's name to its page, a block to its selection, an effect to FX
void presses(LayoutCheck& l, SynthEditor& ed, TestChecks& check) {
    PageBar* bar = l.firstOf<PageBar>([](PageBar&) { return true; });
    PathBar* path = l.firstOf<PathBar>([](PathBar&) { return true; });
    check(bar != nullptr && path != nullptr, "no page bar or no signal path");
    if (!bar || !path) return;
    const auto tabs = bar->tabs();
    for (size_t page = 0; page < tabs.size(); ++page) {
        LayoutCheck::pressAt(*bar, tabs[page].getCentre().toFloat());
        check(ed.page() == (int)page, std::string("a press on ") + Blocks::kPages[page] + " doesn't open it");
    }
    ed.showPage(Blocks::kSynthPage);
    const PathBar::Chips chips = path->laidOut();
    for (size_t block = 0; block < chips.blocks.size(); ++block) {
        LayoutCheck::pressAt(*path, chips.blocks[block].r.getCentre().toFloat());
        const std::string name = chips.blocks[block].name.toStdString();
        check(ed.selected() == (int)block, "a press on " + name + " doesn't select it");
    }
    LayoutCheck::pressAt(*path, chips.effects.front().r.getCentre().toFloat());
    check(ed.page() == Blocks::kFxPage, "a press on an effect doesn't open FX");
    ed.showPage(Blocks::kSynthPage);
}

} // namespace

bool seen(juce::Component* c, juce::Component& root) {
    if (c == nullptr || c->getBounds().isEmpty()) return false;
    for (juce::Component* at = c; at != nullptr && at != &root; at = at->getParentComponent())
        if (!at->isVisible()) return false;
    return true;
}

namespace {

// A patch's note as a session brings it back, and the header told (its timer's refresh)
void withNote(VSynthEmuProcessor& p, SynthEditor& ed, const juce::String& note) {
    p.apvts.state.setProperty("patchNote", note, nullptr);
    juce::MemoryBlock state;
    p.getStateInformation(state);
    p.setStateInformation(state.getData(), (int)state.getSize());
    for (Header* h : LayoutCheck::allOf<Header>(ed.drawing())) h->refresh();
}

// What no parameter would miss (v196, as TEST_UI_LAYOUT had it of the tabbed editor): the build on the header, whole;
// Browse..., ROM... and each PCM OSC's Load...; what a patch asks for that isn't here, under its name, and nothing there
// when it misses nothing
void chrome(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check) {
    const juce::String build = juce::String(xtBuildId()) + "  " + xtBuildTime();
    const auto labelOf = [&l](const juce::String& text) {
        return l.firstOf<juce::Label>([&text](juce::Label& x) { return x.getText() == text; });
    };
    check(seen(labelOf(build), ed), ("the build, " + build + ", isn't on the header").toStdString());
    for (const char* text : { "Browse...", "Save...", "INIT", "ROM..." })   // Save… from v602, INIT v473
        check(seen(l.buttonOf(text), ed), std::string(text) + " isn't on the header");
    for (int osc = 0; osc < Blocks::kOscs; ++osc) setParam(p, Params::oscId(osc, Params::kOscType), 1.0f);
    for (FacedPanel* panel : LayoutCheck::allOf<FacedPanel>(ed.drawing())) panel->refresh();   // as the timer does
    int loads = 0;
    for (juce::TextButton* b : LayoutCheck::allOf<juce::TextButton>(ed.drawing()))
        if (b->getButtonText() == "Load..." && seen(b, ed)) ++loads;
    check(loads == Blocks::kOscs, "each PCM OSC should have its Load..., and " + std::to_string(loads) + " do");
    const juce::String note = "not here: no wave 12";
    withNote(p, ed, "no wave 12");
    check(seen(labelOf(note), ed), "a patch's note isn't under its name");
    l.check("a patch's note");
    withNote(p, ed, {});
    check(!seen(labelOf(note), ed), "a patch's note stays when nothing is missing");
}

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

// Each page, and SYNTH with each block selected, into a folder; then the VC-2's editor's (v453; v499 its own)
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
}

// Every parameter with a control that has moved it, but those no editor has shown (the engine's three, unread and kept
// for old sessions, and Scale Tune) and the Time Trip circle, left to a host's automation where the pad sends the XT's
// controllers (v202); with `list`, the parameters no control reaches, said.  The VC-2 mode's (v451) every one, on its
// pages (v453: no longer held apart; the 36 nothing found reads among them, faint), the set whole and in its order.  From
// v499 each mode's processor has its own alone (PluginMode.h): the VC-2's none of the V-Synth's but the Effects switch,
// the V-Synth's none of the VC-2's.  How many have one.
int coverage(LayoutCheck& l, PluginMode mode, TestChecks& check, bool list) {
    const juce::StringArray unshown { "pitchShift", "timeStretch", "formantShift", "timeTrip" };
    const auto& vc2 = vc2HostParams();
    size_t vc2At = 0;
    int have = 0;
    for (auto* r : l.params) {
        const juce::String& id = r->paramID;
        const bool isVc2 = id.startsWith(kVc2ParamPrefix);
        check(isVc2 == (mode == PluginMode::vc2) || id == Params::kFxOn,
              ("the " + juce::String(isVc2 ? "V-Synth" : "VC-2") + "'s processor has " + id).toStdString());
        const bool inOrder = !isVc2 || (vc2At < vc2.size() && vc2[vc2At++].paramId == id);
        check(inOrder, ("the VC-2's " + id + " out of its set's order").toStdString());
        if (l.reached.count(id) != 0) {
            ++have;
        } else if (list) {
            std::printf("no control: %s\n", id.toRawUTF8());
        } else {
            const bool shownNowhere = !isVc2 && (unshown.contains(id) || id.startsWith("scaleTune"));
            check(shownNowhere, ("no control sets " + id).toStdString());
        }
    }
    const size_t want = mode == PluginMode::vc2 ? vc2.size() : 0;
    check(vc2At == want, "the mode's VC-2 parameters should be " + std::to_string(want));
    return have;
}

// v499: a session one mode's processor saved, given to the other's as a host would, passed over (a V-Synth session's
// patch, zones and waves would reach parameters the VC-2's processor hasn't): a note played after it is numbers
void otherModesSession(VSynthEmuProcessor& from, VSynthEmuProcessor& into, TestChecks& check) {
    juce::MemoryBlock saved;
    from.getStateInformation(saved);
    into.setStateInformation(saved.getData(), (int)saved.getSize());
    const std::vector<float> out = playNote(into, kNoteBlock, kNoteBlocks, 2);
    check(std::ranges::all_of(out, [](float v) { return std::isfinite(v); }),
          "a note after the other mode's session isn't numbers");
}

// An OSC's display and the WAVE page, each of its checks in turn (out of editorTest in v611, which had grown past what
// one function holds)
void wavePageAll(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& rom, const juce::File& work,
                 TestChecks& check) {
    waveChecks(ed, p, work, check);
    wavePageChecks(ed, p, work, check);
    waveCutChecks(ed, p, work, check);
    waveEventChecks(ed, p, work, check);
    waveZoomChecks(ed, p, work, check);
    wavePlayChecks(ed, p, work, check);
    waveStepChecks(ed, p, work, check);   // v690
    wavePreviewChecks(ed, p, rom, work, check);   // v696
    waveBurstChecks(ed, p, work, check);   // v706
    waveSaveChecks(ed, p, work, check);
    waveSaveSlotChecks(ed, p, work, check);   // v678
}

// A processor in a mode with rom.2 in, and its editor under a layout check that walks the editor's drawing (v499: a
// mode's processor and editor each, as each build has one)
struct ModeEditor {
    VSynthEmuProcessor p;
    bool romIn;
    LayoutCheck l;
    SynthEditor& ed;
    ModeEditor(PluginMode mode, const juce::File& rom)
        : p(mode), romIn(p.setRomFile(rom)), l(p), ed(dynamic_cast<SynthEditor&>(*l.ed)) {
        l.root = &ed.drawing();
    }
};

int editorTest(const juce::File& rom, const juce::File& work, const juce::StringArray& rest) {
    TestChecks check { "editor" };
    ModeEditor synth(PluginMode::vsynth, rom);   // the instrument's: the V-Synth (v499)
    check(synth.romIn, "the ROM should load");
    VSynthEmuProcessor& p = synth.p;
    LayoutCheck& l = synth.l;
    SynthEditor& ed = synth.ed;
    freshFaces(ed, check);
    sizes(l, ed, check);
    pagesAndBlocks(l, ed);
    presses(l, ed, check);
    chrome(l, ed, p, check);
    rackChecks(l, ed, p, check);
    lowerChecks(l, ed, p, check);
    pagesChecks(l, ed, check);
    liveChecks(l, ed, p, check);   // before any wave is loaded: the edits as made with nothing playing
    wavePageAll(ed, p, rom, work, check);
    keyChecks(l, ed, p, check);
    viewChecks(l, ed, p, check);   // v719
    padChecks(l, ed, p, check);
    patternChecks(l, ed, p, check);
    learnChecks(l, ed, p, check);
    ringChecks(l, ed, p, check);
    colourChecks(ed, p, work, check);   // v658
    structureFlowChecks(ed, p, check);   // v695
    unheardChecks(ed, p, check);   // v715
    check(!ed.vc2() && l.firstOf<Vc2SynthPage>([](Vc2SynthPage&) { return true; }) == nullptr,
          "the V-Synth's editor has the VC-2's pages");   // v499: its mode's alone
    patchBoxChecks(l, p, rom, work, check);   // its patches load their own controls into the processor
    zoneChecks(l, ed, p, rom, work, check);   // v684, after it: a kit loaded, the panel switched
    libraryChecks(ed, p, work, check);   // v611
    int reached = coverage(l, PluginMode::vsynth, check, rest[0] == "list");

    // The effect build's, the VC-2's (v453; from v499 a processor and editor of its own).  rom.4 in before the processor
    // makes its parameters, so the VC-2's are rom.4's and not stand-ins, as its first instance finds it beside rom.2
    // (vc2FindRomEarly)
    check(xtSynthSetVc2Rom(rom.getSiblingFile("V-SynthXT.rom.4.bin").getFullPathName().toStdString()),
          "rom.4 should load beside rom.2");
    ModeEditor vc2(PluginMode::vc2, rom);
    check(vc2.romIn, "the ROM should load in the VC-2's processor");
    vc2Checks(vc2.l, vc2.ed, vc2.p, check, [&] { sizes(vc2.l, vc2.ed, check); });
    vc2TextChecks(vc2.ed, vc2.p, check);
    vc2ColourChecks(vc2.ed, vc2.p, check);   // v661
    vc2StructureFlowChecks(vc2.ed, check);   // v695
    unheardChecks(vc2.ed, vc2.p, check);   // v715
    noLibrary(vc2.ed, check);   // v611: the instrument's alone (d-26)
    reached += coverage(vc2.l, PluginMode::vc2, check, rest[0] == "list");
    if (rest[0] != "list" && !rest.isEmpty())
        snapshots(ed, vc2.ed, p, juce::File::getCurrentWorkingDirectory().getChildFile(rest[0]), check);
    otherModesSession(p, vc2.p, check);   // the V-Synth's, its patch box's patch in it, into the VC-2's
    const int errors = l.errors + vc2.l.errors;
    check(errors == 0, std::to_string(errors) + " layout errors (said above)");
    return check.summary(std::to_string(l.states + vc2.l.states) + " states, " +
                         std::to_string(l.checked + vc2.l.checked) + " placements, " + std::to_string(reached) +
                         " of " + std::to_string(l.params.size() + vc2.l.params.size()) +
                         " parameters have a control: the V-Synth's " + std::to_string(l.params.size()) +
                         ", the VC-2's " + std::to_string(vc2.l.params.size()) + " (rom.4's " +
                         std::to_string(vc2HostParams().size()) + " and the Effects switch)");
}

}

int main(int argc, char** argv) {
    return testMain(argc, argv, "editor", editorTest);
}
