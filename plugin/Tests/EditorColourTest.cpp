// VSynthEmuEditorTest's checks of the blocks' colours that hold in either mode's editor (EditorColourTest.h; v658,
// research/UI_DESIGN.md "The look"; the VC-2's too, v661): every block on the path holds its own colour on its rack
// panel, its lower views and its envelopes' tiles, and every control in them draws in it, the six told apart; drawn,
// on an OSC whose colour isn't the accent, its lower panel, its tiles, its chip filled or striped and the Time Trip
// column's button following it show its colour and none of the accent; a control in no block keeps the accent.  The
// panels' drawings: EditorColourPanelsTest.cpp
#include "EditorColourTest.h"
#include "../Source/UiBlockColours.h"
#include "../Source/UiLook.h"
#include "../Source/UiLowerPanel.h"
#include "../Source/UiPath.h"
#include "../Source/UiRack.h"
#include "../Source/UiVc2SynthPage.h"
#include <algorithm>
#include <iterator>
#include <map>
#include <set>

namespace {

using BlockColour::drawnOwn;
using BlockColour::holdersOf;

constexpr int kNear = 6;          // how far a drawn pixel may be from a colour, in each channel, to be it
constexpr int kPartsPerOsc = 3;   // an OSC's on the Time Trip column: its follow button, Trip and Beat Keep

// The lower panel of the editor's mode: the VC-2's on its SYNTH page, the V-Synth's its own (UiEditor.h)
LowerPanel& lowerOf(SynthEditor& ed) {
    return ed.vc2() ? ed.vc2Synth().lower() : ed.lower();
}

// The controls under a component that draw in a colour: knobs, bars, switches and buttons
std::vector<juce::Component*> coloured(juce::Component& root) {
    std::vector<juce::Component*> out;
    for (juce::Slider* s : LayoutCheck::allOf<juce::Slider>(root)) out.push_back(s);
    for (juce::Button* b : LayoutCheck::allOf<juce::Button>(root)) out.push_back(b);
    return out;
}

// Each kind's rack panels in its instances' order, as Blocks::Kind orders the kinds (MOD has none)
template <class T>
std::vector<juce::Component*> panelsOf(juce::Component& root) {
    const auto all = LayoutCheck::allOf<T>(root);
    return { all.begin(), all.end() };
}
std::vector<juce::Component*> noPanels(juce::Component&) {
    return {};
}
using PanelsOf = std::vector<juce::Component*> (*)(juce::Component&);
constexpr PanelsOf kPanelsOf[] = { panelsOf<OscPanel>, noPanels, panelsOf<CosmPanel>, panelsOf<AmpPanel> };

// A block's rack panel; none for MOD
juce::Component* panelOf(SynthEditor& ed, int block) {
    const Blocks::Block& b = Blocks::kPath[(size_t)block];
    const auto panels = kPanelsOf[(size_t)b.kind](ed.drawing());
    return (size_t)b.index < panels.size() ? panels[(size_t)b.index] : nullptr;
}

// How many of the controls draw in other than a colour
std::ptrdiff_t drawnOtherThan(const std::vector<juce::Component*>& controls, juce::Colour want) {
    return std::ranges::count_if(controls, [want](juce::Component* c) { return Look::blockColour(*c) != want; });
}

// A holder given its block's colour, and every control in it drawing in that colour
void holdsColour(juce::Component& holder, juce::Colour want, const juce::String& where, TestChecks& check) {
    check(holder.isColourSpecified(Look::blockColourId) && holder.findColour(Look::blockColourId) == want,
          (where + " isn't given its block's colour").toStdString());
    const auto off = drawnOtherThan(coloured(holder), want);
    check(off == 0, (where + ": " + juce::String((int)off) + " controls draw in another colour").toStdString());
}

// Whether a component or a parent of it is given a block's colour
bool inABlock(const juce::Component& c) {
    for (const juce::Component* at = &c; at != nullptr; at = at->getParentComponent())
        if (at->isColourSpecified(Look::blockColourId)) return true;
    return false;
}

// The controls in no block (the header, the effects' pages, a mode's other pages) keep D's accent, and there are some
void outsideKeepsAccent(SynthEditor& ed, TestChecks& check) {
    auto controls = coloured(ed.drawing());
    std::erase_if(controls, [](juce::Component* c) { return inABlock(*c); });
    check(!controls.empty(), "the editor has no control outside the blocks");
    const auto off = drawnOtherThan(controls, Look::accent);
    check(off == 0, std::to_string(off) + " controls in no block draw in other than the accent");
}

// A rack panel's name in its block's colour
void nameHolds(juce::Component& panel, const juce::String& name, juce::Colour want, TestChecks& check) {
    const auto labels = LayoutCheck::allOf<juce::Label>(panel);
    const auto it = std::ranges::find_if(labels, [&name](juce::Label* l) { return l->getText() == name; });
    check(it != labels.end() && (*it)->findColour(juce::Label::textColourId) == want,
          (name + "'s name on its panel isn't in its colour").toStdString());
}

// The structural pass, every block on the path: its colour, held by all that holds its controls; the six told apart
void everyBlockHolds(SynthEditor& ed, TestChecks& check) {
    std::set<juce::uint32> told;
    for (int block = 0; block < Blocks::kCount; ++block) {
        const Blocks::Block& b = Blocks::kPath[(size_t)block];
        const auto want = Blocks::colourOf(b);
        check(want.has_value(), (Blocks::blockName(b) + " has no colour").toStdString());
        if (!want) continue;
        told.insert(want->getARGB());
        const auto holders = holdersOf(ed, block);
        check(!holders.empty(), (Blocks::blockName(b) + " has nothing that holds its controls").toStdString());
        for (juce::Component* h : holders) holdsColour(*h, *want, Blocks::blockName(b), check);
        if (juce::Component* panel = panelOf(ed, block)) nameHolds(*panel, Blocks::blockName(b), *want, check);
    }
    check((int)told.size() == Blocks::kCount, "two blocks share a colour");
}

// The Time Trip column: each OSC's follow button, Trip and Beat Keep in that OSC's colour
void tripHolds(SynthEditor& ed, TestChecks& check) {
    TripColumn* column = theOne<TripColumn>(ed, "Time Trip column", check);
    if (column == nullptr) return;
    std::map<juce::uint32, int> held;
    for (juce::Button* b : LayoutCheck::allOf<juce::Button>(*column))
        if (b->isColourSpecified(Look::blockColourId)) ++held[b->findColour(Look::blockColourId).getARGB()];
    for (int osc = 0; osc < Blocks::kOscs; ++osc) {
        const auto want = Blocks::colourOf({ Blocks::Kind::osc, osc });
        check(want && held[want->getARGB()] == kPartsPerOsc,
              "OSC " + std::to_string(osc + 1) + "'s parts on the Time Trip column aren't in its colour");
    }
}

// How many of an image's pixels are a colour, within kNear in each channel
int pixelsOf(const juce::Image& img, juce::Colour c) {
    const auto near = [](juce::uint8 a, juce::uint8 b) { return std::abs((int)a - (int)b) <= kNear; };
    int n = 0;
    for (int y = 0; y < img.getHeight(); ++y)
        for (int x = 0; x < img.getWidth(); ++x) {
            const juce::Colour px = img.getPixelAt(x, y);
            n += near(px.getRed(), c.getRed()) && near(px.getGreen(), c.getGreen()) && near(px.getBlue(), c.getBlue());
        }
    return n;
}

// A component drawn, counted: its pixels in its block's colour, and in the accent, alone or as a bar's fill over its
// field (Look::barFillAlpha: a bar's pixels are the blend, neither colour)
struct Counts {
    int own, accent;
};
Counts countsIn(juce::Component& c, juce::Colour own) {
    const juce::Image shot = c.createComponentSnapshot(c.getLocalBounds(), true, 1.0f);
    const juce::Colour accentBar = Look::field.interpolatedWith(Look::accent, Look::barFillAlpha);
    return { pixelsOf(shot, own), pixelsOf(shot, Look::accent) + pixelsOf(shot, accentBar) };
}

// The block's lower views, its envelopes' tiles, its chip on the path (filled, then striped) and, for an OSC, the Time
// Trip column following it
void viewsDrawn(SynthEditor& ed, int block, TestChecks& check) {
    const Blocks::Block& b = Blocks::kPath[(size_t)block];
    const juce::Colour own = *Blocks::colourOf(b);
    const juce::String name = Blocks::blockName(b);
    ed.select(block);
    LowerPanel& lower = lowerOf(ed);
    lower.showView(LowerPanel::View::selected);
    drawnOwn(lower, own, name + "'s lower panel", check);
    const juce::Image top = lower.createComponentSnapshot({ lower.getWidth(), 1 }, true, 1.0f);
    check(pixelsOf(top, own) == top.getWidth(), (name + "'s lower panel's top line isn't its colour").toStdString());
    for (juce::Component* h : holdersOf(ed, block))
        if (dynamic_cast<EnvCurve*>(h) != nullptr) drawnOwn(*h, own, name + "'s envelope tile", check);
    if (PathBar* path = theOne<PathBar>(ed, "signal path", check)) {
        check(countsIn(*path, own).own > 0, (name + "'s chip isn't filled with its colour").toStdString());
        ed.select((block + 1) % Blocks::kCount);
        check(countsIn(*path, own).own > 0, (name + "'s chip has no stripe of its colour").toStdString());
    }
    TripColumn* column = theOne<TripColumn>(ed, "Time Trip column", check);
    if (column == nullptr || b.kind != Blocks::Kind::osc) return;
    column->follow(b.index);
    const auto buttons = LayoutCheck::allOf<juce::TextButton>(*column);
    const auto on = std::ranges::find_if(buttons, [](juce::TextButton* t) { return t->getToggleState(); });
    check(on != buttons.end(), "the Time Trip column following " + name.toStdString() + " has no button on");
    if (on != buttons.end()) drawnOwn(**on, own, "the Time Trip column's button following " + name, check);
    column->follow(0);
}

}

namespace BlockColour {

std::vector<juce::Component*> holdersOf(SynthEditor& ed, int block) {
    std::vector<juce::Component*> out;
    if (juce::Component* panel = panelOf(ed, block)) out.push_back(panel);
    LowerPanel& lower = lowerOf(ed);
    const std::initializer_list<juce::Component*> views { lower.envelopes(block), lower.lfo(block), lower.routes(block),
                                                          &lower.details(block) };
    std::ranges::copy_if(views, std::back_inserter(out), [](juce::Component* v) { return v != nullptr; });
    Overview& tiles = lower.allEnvelopes();
    for (int t = 0; t < tiles.tiles(); ++t)
        if (tiles.blockOf(t) == block) out.push_back(&tiles.drawing(t));
    return out;
}

void drawnOwn(juce::Component& c, juce::Colour own, const juce::String& what, TestChecks& check) {
    const Counts d = countsIn(c, own);
    check(d.own > 0, (what + " isn't drawn in its block's colour").toStdString());
    check(d.accent == 0, (what + " still draws " + juce::String(d.accent) + " pixels in the accent").toStdString());
}

int ownPixels(juce::Component& c, juce::Colour own) { return countsIn(c, own).own; }

std::optional<int> drawnBlockOf(Blocks::Kind kind) {
    const auto it = std::ranges::find_if(Blocks::kPath, [kind](const Blocks::Block& b) {
        return b.kind == kind && Blocks::colourOf(b) != std::optional<juce::Colour>(Look::accent);
    });
    if (it == Blocks::kPath.end()) return std::nullopt;
    return (int)std::distance(Blocks::kPath.begin(), it);
}

void blockChecks(SynthEditor& ed, TestChecks& check) {
    ed.showPage(Blocks::kSynthPage);
    everyBlockHolds(ed, check);
    tripHolds(ed, check);
    outsideKeepsAccent(ed, check);
    const auto osc = drawnBlockOf(Blocks::Kind::osc);
    check(osc.has_value(), "no OSC has a colour other than the accent");
    if (osc) viewsDrawn(ed, *osc, check);
    ed.select(Blocks::kFirstSelected);
}

}
