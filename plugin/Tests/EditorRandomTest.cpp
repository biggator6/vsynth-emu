// Randomize's window (EditorTest.h, v740; research/UI_DESIGN.md {#patch-random}), each control through its own click:
// Randomize… in the patch box's menu; every part of the window in it, none over another; its buttons as the processor's
// ask, kept for the next window; what can't be pressed greyed, and why said; a press and Back.  What a press draws is
// RandomTest.cpp's.
#include "EditorTest.h"
#include "TestPatches.h"
#include "../Source/PluginFactoryBank.h"
#include "../Source/PluginPatchParts.h"
#include "../Source/UiPatchBox.h"
#include "../Source/UiPatchRandom.h"

namespace {
void clicked(juce::Button& b) {
    if (b.getClickingTogglesState()) b.setToggleState(!b.getToggleState(), juce::dontSendNotification);
    b.onClick();
}

void nothingOver(PatchRandomView& view, TestChecks& check) {
    for (int a = 0; a < view.getNumChildComponents(); ++a) {
        const auto one = view.getChildComponent(a)->getBounds();
        check(!one.isEmpty() && view.getLocalBounds().contains(one), "Randomize's window should hold each part");
        for (int b = 0; b < a; ++b)
            check(!one.intersects(view.getChildComponent(b)->getBounds()), "Randomize's window: none over another");
    }
}
} // namespace

void randomViewChecks(LayoutCheck& l, VSynthEmuProcessor& p, TestChecks& check) {
    PatchBox* box = l.firstOf<PatchBox>([](PatchBox&) { return true; });
    if (!box) return check(false, "the patch box");
    const juce::PopupMenu menu = box->projectMenu();
    juce::PopupMenu::MenuItemIterator items(menu);
    bool there = false;
    while (items.next()) there = there || (items.getItem().text == "Randomize..." && items.getItem().isEnabled);
    check(there, "Randomize... in the patch box's menu");
    std::string why;
    check(writeFactoryBank(PluginMode::vsynth, &why), "the factory project: " + why);
    p.random().ask = {};
    p.random().forget();
    int presses = 0;
    PatchRandomView view(p, [&presses] { ++presses; });
    nothingOver(view, check);
    check(!view.randomize().isEnabled() && view.said().contains("Choose"), "with no part chosen, it says to choose");
    check(!view.back().isEnabled(), "and there is nothing to go back to");
    for (size_t i = 0; i < kXtBlendParts; ++i) {
        const auto part = static_cast<XtBlendPart>(i);
        clicked(view.partButton(part));
        check(p.random().ask.parts[i] && view.randomize().isEnabled(), "a part chosen");
        if (part != XtBlendPart::tva) clicked(view.partButton(part));
    }
    check(p.random().ask.any() && p.random().ask.parts[static_cast<size_t>(XtBlendPart::tva)], "the TVA alone");
    view.amount().setValue(0.0, juce::sendNotificationSync);
    check(!view.randomize().isEnabled() && view.said().contains("Amount"), "an Amount of 0 greys it, and is said");
    view.amount().setValue(60.0, juce::sendNotificationSync);
    clicked(view.types());
    check(p.random().ask.amount == 60 && p.random().ask.types, "the Amount and Change types asked for");
    std::vector<uint8_t> was, now, back;
    check(PluginPatchParts::now(p, 0, was), "what plays");
    check(encodesDone(p), "its waves");
    clicked(view.randomize());
    check(presses == 1 && view.said().startsWith("Changed"), "a press: " + view.said().toStdString());
    check(view.back().isEnabled() && PluginPatchParts::now(p, 0, now) && now != was, "it changes what plays");
    {
        PatchRandomView again(p, {});
        check(again.partButton(XtBlendPart::tva).getToggleState() && again.types().getToggleState()
                  && again.amount().getValue() == 60.0 && again.back().isEnabled(),
              "a window opened again has what was chosen");
    }
    clicked(view.back());
    check(presses == 2 && PluginPatchParts::now(p, 0, back) && back == was, "Back: " + view.said().toStdString());
    check(!view.back().isEnabled(), "and then none");
    p.random().ask = {};
}
