// VSynthEmuEditorTest's checks of the skins (v720; research/UI_DESIGN.md, "The skins"), in either mode's editor: each
// skin's colours told apart from what they are drawn on; each chosen from the View menu worn, kept, ticked, and drawn
// by every open editor with nothing of another skin's grounds left, the page and block as they were
#include "EditorTest.h"
#include "EditorColourTest.h"
#include "../Source/UiBlockColours.h"
#include "../Source/UiFooter.h"
#include "../Source/UiSkin.h"
#include "../Source/UiViewMenu.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace {

using Skins::Argb;
using Skins::Skin;

constexpr double kText = 4.5, kMark = 3.0;   // WCAG 2's least contrast for text, and for what isn't text

// One channel's light, as WCAG 2 has it
double linear(juce::uint8 channel) {
    const double c = channel / 255.0;
    return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

double luminance(Argb argb) {
    const juce::Colour c(argb);
    return 0.2126 * linear(c.getRed()) + 0.7152 * linear(c.getGreen()) + 0.0722 * linear(c.getBlue());
}

double contrast(Argb a, Argb b) {
    const auto [low, high] = std::minmax(luminance(a), luminance(b));
    return (high + 0.05) / (low + 0.05);
}

// A colour of a skin by its name, for a failure to say
struct Named {
    const char* name;
    Argb Skin::*of;
};
constexpr Named kGrounds[] = { { "ground", &Skin::ground }, { "header", &Skin::header }, { "panel", &Skin::panel },
                               { "raised", &Skin::raised }, { "lower", &Skin::lower },   { "field", &Skin::field } };
constexpr Named kTexts[] = { { "text", &Skin::text }, { "label", &Skin::label }, { "muted", &Skin::muted } };
constexpr Named kMeanings[] = { { "accent", &Skin::accent }, { "mod", &Skin::mod },         { "ready", &Skin::ready },
                                { "warning", &Skin::warning }, { "dim", &Skin::dim } };

// Every colour against what it is drawn on
void readable(const Skin& s, TestChecks& check) {
    const auto holds = [&](Argb a, Argb b, double least, const std::string& what) {
        const double got = contrast(a, b);
        check(got >= least, std::string(s.name) + ": " + what + " is " + std::to_string(got) + ":1");
    };
    for (const Named& ground : kGrounds)
        for (const Named& text : kTexts)
            holds(s.*text.of, s.*ground.of, kText, std::string(text.name) + " on " + ground.name);
    holds(s.text, s.divider, kText, "text on the selected entry");
    for (const Named& mark : kMeanings) holds(s.*mark.of, s.panel, kMark, std::string(mark.name) + " on a panel");
    holds(s.onLit, s.accent, kText, "text on the accent");
    holds(s.onLit, s.mod, kText, "text on the modulation's colour");
    holds(s.onChosen, s.accent, kText, "a chosen button's text");
    holds(s.whiteKey, s.blackKey, kText, "a white key by a black one");
    for (size_t b = 0; b < s.blocks.size(); ++b) {
        const std::string block = "block " + std::to_string(b);
        holds(s.blocks[b], s.panel, kMark, block + " on a panel");
        holds(s.onLit, s.blocks[b], kText, "text on " + block);
    }
}

// The skin worn as the controls take it: each zone's colour told from the page bar and from what is written on it, the
// blocks' its own, and JUCE's own parts in its light or dark scheme with a menu in D's panel and text
void wornWhole(SynthEditor& ed, const Skin& skin, TestChecks& check) {
    constexpr int kZones = 16;
    const std::string name = skin.name;
    for (int zone = 0; zone < kZones; ++zone) {
        const Argb own = Footer::zoneColour(zone).getARGB();
        const double low = std::min(contrast(own, skin.ground), contrast(own, skin.onLit));
        check(low >= kMark, name + ": zone " + std::to_string(zone + 1) + "'s colour is " + std::to_string(low) + ":1");
    }
    for (size_t b = 0; b < Blocks::kPath.size(); ++b)
        check(Blocks::colourOf(Blocks::kPath[b]) == juce::Colour(skin.blocks[b]),
              name + ": block " + std::to_string(b) + " isn't in the skin's colour");
    auto* feel = dynamic_cast<juce::LookAndFeel_V4*>(&ed.getLookAndFeel());
    using Scheme = juce::LookAndFeel_V4::ColourScheme;
    check(feel != nullptr && ed.findColour(juce::PopupMenu::backgroundColourId) == juce::Colour(skin.panel) &&
              ed.findColour(juce::PopupMenu::textColourId) == juce::Colour(skin.text),
          name + ": a menu isn't in its colours");
    if (feel == nullptr) return;
    const juce::Colour window = Scheme(feel->getCurrentColourScheme()).getUIColour(Scheme::windowBackground);
    check((window.getPerceivedBrightness() > 0.5f) == skin.light, name + ": JUCE's own parts are in the other scheme");
}

LowerPanel& lowerOf(SynthEditor& ed) {
    return ed.vc2() ? ed.vc2Synth().lower() : ed.lower();
}

// The View menu's item for a skin, as the menu now stands
juce::PopupMenu::Item itemOf(const Skin& skin) {
    const juce::PopupMenu menu = ViewMenu::viewItems(1.0f, Look::maxScale);
    for (juce::PopupMenu::MenuItemIterator it(menu); it.next();)
        if (ViewMenu::skinAsked(it.getItem().itemID) == &skin) return it.getItem();
    return {};
}

// Whether a pixel is the corner of a patch of one colour: a surface, where a glyph's edge only passes through it
bool flatAt(const juce::Image& shot, int x, int y, Argb colour) {
    constexpr int kPatch = 3;
    for (int dy = 0; dy < kPatch; ++dy)
        for (int dx = 0; dx < kPatch; ++dx)
            if (shot.getPixelAt(x + dx, y + dy).getARGB() != colour) return false;
    return true;
}

// How much of a picture is a patch of one of the grounds of `other` that `worn` hasn't among any of its colours (a
// pixel past the picture's edge is clear, so none is a patch there)
int leftOf(const juce::Image& shot, const Skin& other, const Skin& worn) {
    std::set<Argb> theirs;
    for (const Named& g : kGrounds) theirs.insert(other.*g.of);
    for (const Named& g : kGrounds) theirs.erase(worn.*g.of);
    theirs.erase(worn.blackKey);
    theirs.erase(worn.whiteKey);
    theirs.erase(worn.text);
    int n = 0;
    for (int y = 0; y < shot.getHeight(); ++y)
        for (int x = 0; x < shot.getWidth(); ++x) {
            const Argb colour = shot.getPixelAt(x, y).getARGB();
            if (theirs.contains(colour) && flatAt(shot, x, y, colour)) ++n;
        }
    return n;
}

// Each page of an editor in the skin worn, with none of the skin before it on any
void pagesIn(SynthEditor& ed, const Skin& before, TestChecks& check) {
    constexpr int kPagesMost = 8;
    const int was = ed.page();
    for (int page = 0; page < kPagesMost; ++page) {
        ed.showPage(page);
        if (ed.page() != page) break;   // past the mode's last
        ed.refresh();
        const juce::Image shot = ed.createComponentSnapshot(ed.getLocalBounds(), true, 1.0f);
        const int left = leftOf(shot, before, Skins::worn());
        check(left == 0, std::string(Skins::worn().name) + ", page " + std::to_string(page) + ": " +
                                   std::to_string(left) + " patches are still " + before.name + "'s");
    }
    ed.showPage(was);
}

// A skin chosen from an editor's menu: worn, kept and ticked, that editor and another open one drawn again in it with
// the page, the block and the lower view they had, the blocks in its colours and the layout holding
void chosen(LayoutCheck& l, SynthEditor& ed, SynthEditor& other, const Skin& skin, TestChecks& check) {
    constexpr int kBlock = 1;
    const std::string name = skin.name;
    const Skin& before = Skins::worn();
    ed.showPage(Blocks::kFxPage);
    ed.select(kBlock);
    lowerOf(ed).showView(LowerPanel::View::details);
    ed.showKeyboard(false);
    ed.setScale(Look::minScale);
    const auto item = itemOf(skin);
    check(item.text == juce::String(skin.name), name + " isn't in the View menu");
    ed.chooseView(item.itemID);
    other.refresh();   // its timer's
    check(&Skins::worn() == &skin && &Skins::kept() == &skin, name + " chosen isn't worn and kept");
    check(itemOf(skin).isTicked && (&before == &skin || !itemOf(before).isTicked), name + " isn't the one ticked");
    check(ed.page() == Blocks::kFxPage && ed.selected() == kBlock, name + " chosen moves the page or the block");
    check(std::abs(ed.scale() - Look::minScale) < 0.002f, name + " chosen resizes the window");
    check(!ed.keyboardShown(), name + " chosen unfolds the keyboard");
    check(lowerOf(ed).view() == LowerPanel::View::details, name + " chosen changes the lower panel's view");
    wornWhole(ed, skin, check);
    ed.showKeyboard(true);
    ed.setScale(1.0f);
    if (&before != &skin)
        for (SynthEditor* e : { &ed, &other }) pagesIn(*e, before, check);
    BlockColour::blockChecks(ed, check);
    l.root = &ed.drawing();
    l.check("the skin " + juce::String(skin.name));
}

}

void skinChecks(VSynthEmuProcessor& p, TestChecks& check) {
    const auto skins = Skins::all();
    check(&Skins::kept() == &skins.front(), "with none kept, the first skin isn't the one");
    for (const Skin& s : skins) readable(s, check);
    LayoutCheck l(p), second(p);
    auto& ed = dynamic_cast<SynthEditor&>(*l.ed);
    auto& other = dynamic_cast<SynthEditor&>(*second.ed);
    for (const Skin& s : skins) chosen(l, ed, other, s, check);
    {
        Skins::wear(skins.front());   // as a process that has worn none yet
        SynthEditor next(p);
        check(&Skins::worn() == &skins.back(), "the next editor opens in another skin than the one kept");
    }
    ed.chooseView(itemOf(skins.front()).itemID);
    other.refresh();
    pagesIn(ed, skins.back(), check);
    check(l.errors == 0, std::to_string(l.errors) + " layout errors in a skin (said above)");
}
