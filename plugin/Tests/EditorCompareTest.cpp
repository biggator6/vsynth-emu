// The patch box's Compare (v739; research/UI_DESIGN.md {#patch-compare}), on EditorCategoryTest.cpp's project: a
// patch browsed, it can be pressed; pressed, it lights and the line says the saved patch loads, then that it is heard;
// pressed again, or a save made, it is off and the line the project's again; with the file gone it is grey, saying why.
// The editor's closing ends it.
#include "EditorTest.h"
#include "TestCategories.h"
#include "../Source/PluginFactoryBank.h"
#include "../Source/UiPatchBox.h"

namespace {
bool lineSays(LayoutCheck& l, const juce::String& begins) {
    const auto shown = [&begins](juce::Label& x) { return x.isVisible() && x.getText().startsWith(begins); };
    return l.firstOf<juce::Label>(shown) != nullptr;
}
} // namespace

void compareBoxChecks(LayoutCheck& l, VSynthEmuProcessor& p, const juce::File& work, TestChecks& check) {
    using State = PluginCompare::State;
    constexpr int kWaitMs = 20, kTries = 3000;
    PatchBox* box = l.firstOf<PatchBox>([](PatchBox&) { return true; });
    juce::Button* button = l.buttonOf("Compare");
    const ProjectPatches from = projectAt(work.getChildFile("BoxCategory.prj"), "p00");
    if (!box || !button || from.patches.size() < 2) return check(false, "Compare's button and a project");
    PluginCompare& c = p.compare();
    const auto heard = [&] {   // as a press leaves it, then as it is once the saved patch is heard
        button->onClick();
        for (int i = 0; i < kTries && c.state() == State::loading; ++i) {
            juce::Thread::sleep(kWaitMs);
            c.tick();
        }
        box->refresh();
        return c.state() == State::on && button->getToggleState() && lineSays(l, "Compare: the saved patch is heard");
    };
    check(browsePatch(p, from.patches[0]) && encodesDone(p), "a patch");
    box->refresh();
    check(button->isVisible() && button->isEnabled() && !button->getToggleState(), "it should be there to press");
    c.start();
    box->refresh();
    const bool loads = c.state() == State::on || lineSays(l, "Compare: loading the saved patch");
    check(loads && button->getToggleState(), "lit while it loads, the line saying so");
    button->onClick();
    check(c.state() == State::off && !button->getToggleState() && !lineSays(l, "Compare"),
          "a press should take it off, the line saying nothing of it");
    check(heard(), "pressed, the saved patch heard, lit and said");
    box->followSaved(from.patches[0]);
    check(c.state() == State::off && !button->getToggleState(), "a save should end it");
    check(heard(), "and pressed again");
    { const PatchBox closing(p); }   // as an editor closed takes its own away
    check(c.state() == State::off, "the editor's closing should end it");
    const juce::File aside = from.patches[0].getSiblingFile("aside");
    check(from.patches[0].moveFileTo(aside), "the file moved aside");
    box->refresh();
    check(!button->isEnabled() && button->getTooltip().contains("no saved patch"), "grey with nothing saved, and why");
    check(aside.moveFileTo(from.patches[0]), "and back");
    box->refresh();
    check(button->isEnabled(), "to press again");
}
