// The ZONES page in Rhythm mode (EditorTest.h, v733; research/UI_DESIGN.md {#kit-page}), on the patch box's checks'
// project (TestKits.h), whose R01 it loads:
// - the zones' cells away and the kit's cards in their place, laid out whole; the other way with a patch;
// - a press on the graph's key putting the panel on it, in another patch of the kit too, the card, the page bar's
//   selector and the footer following; a tab showing its own amount, the key's knob moving the graph;
// - ‹ and › to the keys beside, grey at the kit's ends; Select Note by KBD taking a key played, none with it off.
#include "EditorTest.h"
#include "TestControls.h"
#include "TestKits.h"
#include "TestSnapshot.h"
#include "../Source/UiFooter.h"
#include "../Source/UiKitPage.h"
#include "../Source/UiPageBar.h"

namespace {

constexpr int kC2 = 36, kC7 = 96, kGs3 = 56, kD5 = 74, kF6 = 89;   // keys of four of the kit's patches

struct PageAt {
    SynthEditor& ed;
    VSynthEmuProcessor& p;
    KitPage& kit;
    TestChecks& check;

    // The editor's timer twice, the first waiting for what the load or a switch left encoding
    void settle() const {
        ed.refresh();
        encodesDone(p);
        ed.refresh();
    }
    void on(int key, const std::string& what) const {
        settle();
        const bool there = PluginKitKeys::current(p) == key && kit.graph().shown().selected == key;
        check(there, "the kit's page: " + what + " should put the panel on key " + std::to_string(key));
    }
};

// A key pressed and let go on a host's keyboard, one block of it
void playKey(VSynthEmuProcessor& p, int key) {
    constexpr int kBlock = 480;
    juce::AudioBuffer<float> buffer(2, kBlock);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, key, (juce::uint8)100), 0);
    midi.addEvent(juce::MidiMessage::noteOff(1, key), 1);
    p.processBlock(buffer, midi);
}

juce::Image drawingOf(juce::Component& c) {
    return c.createComponentSnapshot(c.getLocalBounds(), true, 1.0f);
}

// A press on the graph, and what follows the panel
void pressOnGraph(const PageAt& at, ZoneSelector& sel, Footer& footer) {
    KitGraph& graph = at.kit.graph();
    TestChecks& check = at.check;
    const juce::Image before = drawingOf(footer);
    const juce::Point<int> on = graph.column(kGs3).getCentre();
    check(hits(at.ed, graph, on), "the kit's page: its graph hit where a key is drawn");
    LayoutCheck::pressAt(graph, on.toFloat());
    at.on(kGs3, "a press on the graph");
    check(at.p.panelNumber() / kXtZones == 1 && sel.name() == "KEY G#3" && sel.zone() == kGs3,
          "the page bar's selector on the key, not \"" + sel.name().toStdString() + "\"");
    const std::string said = at.kit.saidOfKey().toStdString();
    check(at.kit.saidOfKey().contains("patch 494"), "the card should name the key's patch: " + said);
    check(!sameImage(before, drawingOf(footer)), "the footer's mark should move with the key");
}

// Each tab's amount, as the key's own knob sets it, drawn
void amountsDrawn(const PageAt& at) {
    KitGraph& graph = at.kit.graph();
    Tabs& tabs = at.kit.amounts();
    for (size_t tab = 0; tab < kKitAmounts.size(); ++tab) {
        const KitAmount& amount = kKitAmounts[tab];
        LayoutCheck::pressAt(tabs, tabs.tabs()[tab].getCentre().toFloat());
        const float was = paramValue(at.p, amount.id), to = was > 20.0f ? 11.0f : 47.0f;
        at.ed.refresh();
        const juce::Image before = drawingOf(graph);
        setParam(at.p, amount.id, to);
        at.ed.refresh();
        const KitGraph::Shown& shown = graph.shown();
        const bool itsOwn = shown.amount == tab && shown.range->paramID == amount.id;
        const bool follows = shown.keys[(size_t)(kGs3 - kC2)].amount[tab] == (int)to;
        at.check(itsOwn && follows && !sameImage(before, drawingOf(graph)),
                 std::string(amount.name) + " should be drawn as its knob sets it");
        setParam(at.p, amount.id, was);
    }
    LayoutCheck::pressAt(tabs, tabs.tabs().front().getCentre().toFloat());
}

void arrowKeys(const PageAt& at) {
    TestChecks& check = at.check;
    at.kit.graph().onPick(kGs3);
    at.on(kGs3, "a pick");
    at.kit.after().onClick();
    at.on(kGs3 + 1, "\xe2\x80\xba");
    at.kit.before().onClick();
    at.on(kGs3, "\xe2\x80\xb9");
    at.kit.graph().onPick(kC7);
    at.on(kC7, "a pick of the top key");
    check(!at.kit.after().isEnabled() && at.kit.before().isEnabled(), "at C7 \xe2\x80\xba should be grey alone");
    at.kit.graph().onPick(kC2);
    at.on(kC2, "a pick of the bottom key");
    check(at.kit.after().isEnabled() && !at.kit.before().isEnabled(), "at C2 \xe2\x80\xb9 should be grey alone");
}

void byKeyboard(const PageAt& at) {
    juce::ToggleButton& by = at.kit.byKeyboard();
    const auto turn = [&by](bool on) {
        by.setToggleState(on, juce::dontSendNotification);
        by.onClick();
    };
    turn(true);
    at.p.prepareToPlay(48000.0, 480);
    playKey(at.p, kD5);
    at.on(kD5, "a key played");
    playKey(at.p, kC2 - 1);
    at.on(kD5, "a key played outside the kit, passed over,");
    turn(false);
    playKey(at.p, kF6);
    at.on(kD5, "a key played with Select Note by KBD off, passed over,");
    at.check(!KitPage(at.p).byKeyboard().getToggleState(), "Select Note by KBD should stay off in the session");
    turn(true);
    at.ed.showPage(Blocks::kSynthPage);
    playKey(at.p, kGs3);
    at.ed.showPage(Blocks::kZonesPage);
    at.on(kD5, "a key played with another page up, passed over,");
}

} // namespace

void kitPageChecks(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& work,
                   const juce::String& shots, TestChecks& check) {
    auto* page = shownPage<KitZonesPage>(ed, Blocks::kZonesPage, check);
    PageBar* bar = l.firstOf<PageBar>([](PageBar&) { return true; });
    Footer* footer = theOne<Footer>(ed, "footer", check);
    if (page == nullptr || bar == nullptr || footer == nullptr) return;
    KitPage& kit = page->kit();
    ed.refresh();
    check(!seen(&kit, ed) && seen(&page->cell(0), ed), "with a patch the ZONES page should show its zones");
    const ProjectPatches from = projectAt(work.getChildFile("BoxKits.prj"), "p00");
    std::string why;
    check(PluginKits::load(p, from, 1, &why), "R01 should load: " + why);
    const PageAt at { ed, p, kit, check };
    at.settle();
    check(seen(&kit, ed) && !seen(&page->cell(0), ed), "in Rhythm mode the kit's cards should be in the zones' place");
    check(kit.byKeyboard().getToggleState(), "Select Note by KBD should be on as the page opens");
    l.check("the kit's page");
    pressOnGraph(at, bar->zoneSelector(), *footer);
    amountsDrawn(at);
    if (shots.isNotEmpty()) {
        const juce::File dir = juce::File::getCurrentWorkingDirectory().getChildFile(shots);
        const bool drawn = dir.createDirectory().wasOk() && writeSnapshot(ed, dir.getChildFile("kit-page.png"));
        check(drawn, "the kit's page drawn");
    }
    movesOwn(l, kit, "the kit's page", {}, check);
    at.settle();
    arrowKeys(at);
    byKeyboard(at);
    check(p.loadPatch(patchNumbered(from, 1)), "a patch again");
    at.settle();
    check(!seen(&kit, ed) && seen(&page->cell(0), ed), "and its zones with it");
    ed.showPage(Blocks::kSynthPage);
}
