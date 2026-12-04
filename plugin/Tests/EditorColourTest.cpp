// VSynthEmuEditorTest's checks of the blocks' colours (EditorTest.h; v658, research/UI_DESIGN.md "The look"): every
// block on the V-Synth's path holds its own colour on its rack panel, its lower views and its envelopes' tiles, and
// every control in them draws in it, the six told apart; drawn, once on each template's instance whose colour isn't the
// accent, its parts show its colour and none of the accent; the path's chip filled with it or striped; the VC-2's
// editor holds none
#include "EditorTest.h"
#include "TestControls.h"
#include "TestWave.h"
#include "../Source/PluginParamIds.h"
#include "../Source/UiBlockColours.h"
#include "../Source/UiLook.h"
#include "../Source/UiLowerPanel.h"
#include "../Source/UiPath.h"
#include "../Source/UiRack.h"
#include <algorithm>
#include <map>
#include <set>

namespace {

constexpr int kNear = 6;               // how far a drawn pixel may be from a colour, in each channel, to be it
constexpr int kPartsPerOsc = 3;        // an OSC's on the Time Trip column: its follow button, Trip and Beat Keep
constexpr float kAnalogType = 0.0f;    // OSC Type's ANALOG (Params::kOscTypePcm is its PCM)
constexpr float kResponseType = 0.0f;  // COSM Type's first, whose display is its response's curve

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

// What holds a block's controls: its rack panel (first, where it has one), its lower views and its envelopes' tiles
std::vector<juce::Component*> holdersOf(SynthEditor& ed, int block) {
    std::vector<juce::Component*> out;
    if (juce::Component* panel = panelOf(ed, block)) out.push_back(panel);
    LowerPanel& lower = ed.lower();
    const std::initializer_list<juce::Component*> views { lower.envelopes(block), lower.lfo(block), lower.routes(block),
                                                          &lower.details(block) };
    std::ranges::copy_if(views, std::back_inserter(out), [](juce::Component* v) { return v != nullptr; });
    Overview& tiles = lower.allEnvelopes();
    for (int t = 0; t < tiles.tiles(); ++t)
        if (tiles.blockOf(t) == block) out.push_back(&tiles.drawing(t));
    return out;
}

// A holder given its block's colour, and every control in it drawing in that colour
void holdsColour(juce::Component& holder, juce::Colour want, const juce::String& where, TestChecks& check) {
    check(holder.isColourSpecified(Look::blockColourId) && holder.findColour(Look::blockColourId) == want,
          (where + " isn't given its block's colour").toStdString());
    const auto controls = coloured(holder);
    const auto other = [want](juce::Component* c) { return Look::blockColour(*c) != want; };
    const auto off = std::ranges::count_if(controls, other);
    check(off == 0, (where + ": " + juce::String((int)off) + " controls draw in another colour").toStdString());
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

// Drawn in its block's colour with none of the accent left
void drawnOwn(juce::Component& c, juce::Colour own, const juce::String& what, TestChecks& check) {
    const Counts d = countsIn(c, own);
    check(d.own > 0, (what + " isn't drawn in its block's colour").toStdString());
    check(d.accent == 0, (what + " still draws " + juce::String(d.accent) + " pixels in the accent").toStdString());
}

// The block a kind's drawing is checked on: its first whose colour isn't the accent, so a part left in the accent
// shows (the first OSC's colour is the accent); -1 if none
int drawnBlockOf(Blocks::Kind kind) {
    const auto it = std::ranges::find_if(Blocks::kPath, [kind](const Blocks::Block& b) {
        return b.kind == kind && Blocks::colourOf(b) != std::optional<juce::Colour>(Look::accent);
    });
    return it == Blocks::kPath.end() ? -1 : (int)std::distance(Blocks::kPath.begin(), it);
}

// A parameter set for a check and put back as it was found after it
void withParam(VSynthEmuProcessor& p, const juce::String& id, float value, const std::function<void()>& during) {
    auto* param = p.apvts.getParameter(id);
    const float was = param != nullptr ? param->convertFrom0to1(param->getValue()) : 0.0f;
    setParam(p, id, value);
    during();
    setParam(p, id, was);
}

// An OSC's panel drawn, the OSC on and selected: on ANALOG its cycles, on PCM a wave loaded; its knobs, its switch and
// its border with them
void oscDrawn(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& work, int block, TestChecks& check) {
    const Blocks::Block& b = Blocks::kPath[(size_t)block];
    const juce::Colour own = *Blocks::colourOf(b);
    auto& panel = dynamic_cast<OscPanel&>(*holdersOf(ed, block).front());
    const juce::String type = Params::oscId(b.index, Params::kOscType), name = Blocks::blockName(b);
    ed.select(block);
    withParam(p, Params::oscId(b.index, Params::kOscSwitch), 1.0f, [&] {
        withParam(p, type, kAnalogType, [&] {
            panel.refresh();
            drawnOwn(panel, own, name + "'s panel on ANALOG", check);
        });
        withParam(p, type, (float)Params::kOscTypePcm, [&] {
            p.loadFile(writeTestWave(work, 1), b.index);
            panel.refresh();
            drawnOwn(panel, own, name + "'s panel on PCM with a wave", check);
        });
    });
    panel.refresh();
}

// A COSM's panel drawn, the COSM on and selected, on a type whose display is a curve
void cosmDrawn(SynthEditor& ed, VSynthEmuProcessor& p, int block, TestChecks& check) {
    const Blocks::Block& b = Blocks::kPath[(size_t)block];
    auto& panel = dynamic_cast<CosmPanel&>(*holdersOf(ed, block).front());
    ed.select(block);
    withParam(p, Params::cosmId(b.index, "Switch"), 1.0f, [&] {
        withParam(p, Params::cosmId(b.index, "Type"), kResponseType, [&] {
            panel.refresh();
            drawnOwn(panel, *Blocks::colourOf(b), Blocks::blockName(b) + "'s panel", check);
        });
    });
    panel.refresh();
}

// The block's lower views, its envelopes' tiles, its chip on the path (filled, then striped) and, for an OSC, the Time
// Trip column following it
void viewsDrawn(SynthEditor& ed, int block, TestChecks& check) {
    const Blocks::Block& b = Blocks::kPath[(size_t)block];
    const juce::Colour own = *Blocks::colourOf(b);
    const juce::String name = Blocks::blockName(b);
    ed.select(block);
    ed.lower().showView(LowerPanel::View::selected);
    drawnOwn(ed.lower(), own, name + "'s lower panel", check);
    const juce::Image top = ed.lower().createComponentSnapshot({ ed.lower().getWidth(), 1 }, true, 1.0f);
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

void colourChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& work, TestChecks& check) {
    ed.showPage(Blocks::kSynthPage);
    everyBlockHolds(ed, check);
    tripHolds(ed, check);
    const int osc = drawnBlockOf(Blocks::Kind::osc), cosm = drawnBlockOf(Blocks::Kind::cosm);
    check(osc >= 0 && cosm >= 0, "no OSC or no COSM has a colour other than the accent");
    if (osc < 0 || cosm < 0) return;
    oscDrawn(ed, p, work, osc, check);
    cosmDrawn(ed, p, cosm, check);
    viewsDrawn(ed, osc, check);
    ed.select(Blocks::kFirstSelected);
}

void vc2ColourChecks(SynthEditor& vc2, TestChecks& check) {
    const auto all = LayoutCheck::allOf<juce::Component>(vc2.drawing());
    const auto holds = [](juce::Component* c) { return c->isColourSpecified(Look::blockColourId); };
    const auto held = std::ranges::count_if(all, holds);
    check(held == 0, "the VC-2's editor holds " + std::to_string(held) + " block colours; its blocks keep the accent");
    const auto controls = coloured(vc2.drawing());
    const auto other = [](juce::Component* c) { return Look::blockColour(*c) != Look::accent; };
    const auto off = std::ranges::count_if(controls, other);
    check(off == 0, "the VC-2's editor has " + std::to_string(off) + " controls drawing in other than the accent");
}
