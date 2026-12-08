// The panel's zone in the editor (v684; research/UI_DESIGN.md, "The window" and "The pages"), on the image's first kit
// that opens off zone 1 (TestPatches.h's kitOffZone1), its waves copied into the run's folder:
// - the page bar's selector greyed while the kit's waves encode, then on its Current Zone;
// - each arrow hit at its painted centre (its own button back), ‹ switching the panel to the zone before, the footer
//   drawn anew with it;
// - a ZONES page cell hit off its bar (the cell back), its press switching the panel to its zone, which is drawn ringed
//   in its colour and another cell not.
#include "EditorTest.h"
#include "TestPatches.h"
#include "../Source/PluginParamIds.h"
#include "../Source/PluginZonePanel.h"
#include "../Source/UiFooter.h"
#include "../Source/UiLook.h"
#include "../Source/UiPageBar.h"
#include "../Source/UiZonesPage.h"
#include <chrono>
#include <cstdlib>
#include <thread>

namespace {

constexpr int kOffBar = 6;                        // a cell's press this far above its bottom, under its bar and text
constexpr int kNear = 8;                          // a drawn colour's channels within this of the colour asked for

// Whether a press at c's point `at` reaches c: the hit test of the editor's drawing (which holds every control, and is
// shown where the editor's window isn't in a test) at that point of it
bool hits(SynthEditor& ed, juce::Component& c, juce::Point<int> at) {
    juce::Component& drawing = ed.drawing();
    return drawing.getComponentAt(drawing.getLocalPoint(&c, at)) == &c;
}

// A cell's border as drawn: its top edge's middle pixel, against a colour
bool bordered(juce::Component& cell, juce::Colour colour) {
    const juce::Image drawn = cell.createComponentSnapshot(cell.getLocalBounds(), true, 1.0f);
    const juce::Colour got = drawn.getPixelAt(drawn.getWidth() / 2, 0);
    return std::abs(got.getRed() - colour.getRed()) <= kNear && std::abs(got.getGreen() - colour.getGreen()) <= kNear
           && std::abs(got.getBlue() - colour.getBlue()) <= kNear;
}

// v686: a zone's Range Upper typed, on one bar of the template (its zone a parameter): a double-click at its painted
// centre opening the field over it with its value; a key number set by Return; one past 127 and text refused, the value
// as it was and the field kept in the warning colour; Escape closing it unchanged
void typedUpper(TestChecks& check, SynthEditor& ed, VSynthEmuProcessor& p, ZoneCell& cell, int zone) {
    constexpr int kTyped = 40;
    juce::Slider& bar = cell.upper().slider();
    TypedValue* typed = cell.upper().typed();
    if (typed == nullptr) return check(false, "zones: a Range Upper that can be typed");
    juce::TextEditor& field = typed->field();
    const juce::Point<int> centre = bar.getLocalBounds().getCentre();
    check(hits(ed, bar, centre), "zones: a Range Upper hit at its centre");
    bar.mouseDoubleClick(LayoutCheck::mouseAt(bar, centre.toFloat(), centre.toFloat()));
    check(field.isVisible() && field.getBounds() == bar.getBounds()
              && field.getText() == bar.getTextFromValue(bar.getValue()),
          "zones: a double-click opening the field over the bar, its value in it");
    const auto upper = [&p, zone] { return p.apvts.getRawParameterValue(Params::zoneUpperId(zone))->load(); };
    field.setText(juce::String(kTyped));
    field.onReturnKey();
    check(!field.isVisible() && upper() == (float)kTyped, "zones: a typed key number set by Return");
    for (const char* refused : { "128", "high" }) {
        typed->open();
        field.setText(refused);
        field.onReturnKey();
        check(field.isVisible() && upper() == (float)kTyped
                  && field.findColour(juce::TextEditor::textColourId) == Look::warning,
              std::string("zones: \"") + refused + "\" refused, the value as it was");
    }
    field.onEscapeKey();
    check(!field.isVisible() && upper() == (float)kTyped, "zones: Escape closing the field, the value as it was");
}

bool sameImage(const juce::Image& a, const juce::Image& b) {
    for (int y = 0; y < std::min(a.getHeight(), b.getHeight()); ++y)
        for (int x = 0; x < std::min(a.getWidth(), b.getWidth()); ++x)
            if (a.getPixelAt(x, y) != b.getPixelAt(x, y)) return false;
    return true;
}

} // namespace

void zoneChecks(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& rom, const juce::File& work,
                TestChecks& check) {
    const std::vector<ImagePatch> patches = imagePatches(rom);
    const ImagePatch* kit = kitOffZone1(patches);
    PageBar* bar = l.firstOf<PageBar>([](PageBar&) { return true; });
    Footer* footer = theOne<Footer>(ed, "footer", check);
    if (kit == nullptr || bar == nullptr || footer == nullptr)
        return check(false, "zones: a kit, the page bar, the footer");
    ZoneSelector& sel = bar->zoneSelector();
    check(p.loadPatch(patchOnDisk(rom, *kit, work.getChildFile("EditorZones"))), "zones: the kit should load");
    ed.refresh();
    check(!sel.before().isEnabled() && !sel.after().isEnabled(), "zones: the selector greyed while the waves encode");
    encodesDone(p);
    ed.refresh();
    const int a = currentZoneOf(kit->store);
    check(sel.zone() == a && sel.before().isEnabled(), "zones: the selector on the kit's Current Zone, free");
    check(hits(ed, sel.before(), sel.before().getLocalBounds().getCentre()), "zones: \xe2\x80\xb9 hit at its centre");
    check(hits(ed, sel.after(), sel.after().getLocalBounds().getCentre()), "zones: \xe2\x80\xba hit at its centre");
    const juce::Image keysBefore = footer->createComponentSnapshot(footer->getLocalBounds(), true, 1.0f);
    sel.before().onClick();   // what its click runs
    ed.refresh();
    check(p.panelZone() == a - 1 && sel.zone() == a - 1, "zones: \xe2\x80\xb9 switching the panel to the zone before");
    const juce::Image keysAfter = footer->createComponentSnapshot(footer->getLocalBounds(), true, 1.0f);
    check(!sameImage(keysBefore, keysAfter), "zones: the footer's mark moved with the panel");
    ZonesPage* page = shownPage<ZonesPage>(ed, Blocks::kZonesPage, check);
    if (page == nullptr) return;
    constexpr int b = 0;   // zone 1's cell
    ZoneCell& cell = page->cell(b);
    const juce::Point<int> off { cell.getWidth() / 2, cell.getHeight() - kOffBar };
    check(hits(ed, cell, off), "zones: a cell hit off its bar");
    LayoutCheck::pressAt(cell, off.toFloat());
    check(p.panelZone() == b, "zones: a cell's press switching the panel to its zone");
    check(bordered(cell, Footer::zoneColour(b)), "zones: the panel's cell ringed in its colour");
    check(bordered(page->cell(a), Look::edge), "zones: another cell not ringed");
    typedUpper(check, ed, p, cell, b);
    ed.showPage(Blocks::kSynthPage);
}
