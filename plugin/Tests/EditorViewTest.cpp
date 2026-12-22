// VSynthEmuEditorTest's checks of the window's size and the View menu (v719; research/UI_DESIGN.md, "The window")
#include "EditorTest.h"
#include "../Source/PluginAppFolder.h"
#include "../Source/UiViewMenu.h"
#include "../Source/UiWindowSize.h"
#include <cmath>

namespace {

constexpr float kNear = 0.002f;
constexpr int kNoItem = 999;

bool sameScale(float a, float b) {
    return std::abs(a - b) < kNear;
}

// A menu's items that are sizes
std::vector<juce::PopupMenu::Item> sizesOf(const juce::PopupMenu& menu) {
    std::vector<juce::PopupMenu::Item> out;
    for (juce::PopupMenu::MenuItemIterator it(menu); it.next();)
        if (ViewMenu::sizeAsked(it.getItem().itemID)) out.push_back(it.getItem());
    return out;
}

// The menu at the window's scale ticks the item chosen and no other
void ticksOnly(float scale, const juce::PopupMenu::Item& chosen, TestChecks& check) {
    for (const auto& now : sizesOf(ViewMenu::viewItems(scale, Look::maxScale)))
        check(now.isTicked == (now.itemID == chosen.itemID),
              ("at " + chosen.text + ", " + now.text + " is wrongly ticked or not").toStdString());
}

// Each size of the menu chosen: the window at it, the menu then ticking it alone, the layout holding
void everySize(LayoutCheck& l, SynthEditor& ed, TestChecks& check) {
    const auto sizes = sizesOf(ViewMenu::viewItems(1.0f, Look::maxScale));
    check(sizes.size() == WindowSize::kPercents.size(), "the View menu lacks a size");
    for (const auto& item : sizes) {
        const float want = *ViewMenu::sizeAsked(item.itemID);
        const std::string name = item.text.toStdString();
        check(item.text == juce::String(juce::roundToInt(want * 100.0f)) + "%", name + " isn't the size it says");
        ed.chooseView(item.itemID);
        check(sameScale(ed.scale(), want), name + " isn't the window's width");
        check(sameScale((float)ed.getHeight() / Look::height, want), name + " isn't the window's height");
        l.check("the window at " + item.text);
        ticksOnly(ed.scale(), item, check);
    }
    const float last = ed.scale();
    ed.chooseView(kNoItem);
    check(sameScale(ed.scale(), last), "an item that is no size resizes the window");
    ed.setScale(1.0f);
}

// A scale asked for on a screen, and what fits it
struct Fit {
    const char* what;
    float asked;
    juce::Rectangle<int> screen;
    float fits;
};

// A screen the largest sizes don't fit: a size kept opens at the largest that does, and the menu greys those past it
void smallScreen(TestChecks& check) {
    const float down = 875.0f / 750.0f;   // the drawing's 750 on 875, less than the 1440 across allows
    const Fit fits[] = {
        { "2 on a 1440 x 875 screen", 2.0f, { 0, 25, 1440, 875 }, down },
        { "2 on a narrow screen", 2.0f, { 0, 0, 1200, 2000 }, 1.0f },
        { "1 where it fits", 1.0f, { 0, 25, 1440, 875 }, 1.0f },
        { "2 on a tiny screen", 2.0f, { 0, 0, 640, 400 }, Look::minScale },
        { "2 with no screen known", 2.0f, {}, 2.0f },
    };
    for (const Fit& f : fits) {
        const float got = WindowSize::fitting(f.asked, f.screen, Look::height);
        check(sameScale(got, f.fits), std::string(f.what) + " is fitted at " + std::to_string(got));
    }
    for (const auto& item : sizesOf(ViewMenu::viewItems(1.0f, down)))
        check(item.isEnabled == (*ViewMenu::sizeAsked(item.itemID) <= down),
              item.text.toStdString() + " on a small screen is wrongly on or off");
}

// The size kept: an editor left at another size opens the next at it, on another project too; one opened and closed
// writes nothing; a setting past the limits is brought inside them
void keptSize(VSynthEmuProcessor& p, TestChecks& check) {
    constexpr float kLeft = 0.9f, kPast = 9.0f;
    { SynthEditor untouched(p); }
    check(!appSettings()->containsKey(WindowSize::kKey), "an editor nobody resized keeps a size");
    { SynthEditor(p).setScale(kLeft); }
    check(sameScale(WindowSize::kept(), kLeft), "a resized editor's size isn't kept");
    {
        VSynthEmuProcessor other(p.mode());
        SynthEditor next(other);
        check(sameScale(next.scale(), kLeft), "the next editor opens at " + std::to_string(next.scale()));
        next.showKeyboard(false);
        check(sameScale(next.scale(), kLeft), "folding the keyboard changes the scale");
        next.setScale(Look::minScale);
        check(sameScale((float)next.getHeight() / (float)(Look::height - Look::footerH), next.scale()),
              "folded, a size chosen has the keyboard's height");
    }
    WindowSize::keep(kPast);
    check(sameScale(WindowSize::kept(), Look::maxScale), "a size kept past the largest isn't brought to it");
    WindowSize::keep(1.0f);
}

}

void viewChecks(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check) {
    PageBar* bar = theOne<PageBar>(ed, "page bar", check);
    check(bar != nullptr && seen(&bar->viewButton(), ed), "no View button");
    smallScreen(check);
    keptSize(p, check);
    everySize(l, ed, check);
}
