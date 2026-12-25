// The patch box in Rhythm mode (EditorTest.h, v732; research/UI_DESIGN.md {#patch-box}), on TestKits.h's project, which
// holds R01 and R02: RHYTHM grey in a project with no kit, its tooltip saying so; chosen, the box names the kit and says
// which of four it is, INIT grey; ▶ goes to R02 and greys there, R03 and R04 having no patch; PATCH goes back to the
// patch browsed before.  Each button pressed through its own click.
#include "EditorTest.h"
#include "TestKits.h"
#include "../Source/PluginFactoryBank.h"
#include "../Source/UiPatchBox.h"

namespace {
bool saysText(LayoutCheck& l, const juce::String& text) {
    return l.firstOf<juce::Label>([&text](juce::Label& x) { return x.getText() == text; }) != nullptr;
}

juce::TextButton* named(LayoutCheck& l, const juce::String& text) {
    return l.firstOf<juce::TextButton>([&text](juce::TextButton& b) { return b.getButtonText() == text; });
}
} // namespace

void kitBoxChecks(LayoutCheck& l, VSynthEmuProcessor& p, const juce::File& rom, const juce::File& work,
                  TestChecks& check) {
    PatchBox* box = l.firstOf<PatchBox>([](PatchBox&) { return true; });
    juce::TextButton *patch = named(l, "PATCH"), *rhythm = named(l, "RHYTHM"), *init = named(l, "INIT");
    juce::Button *prev = l.buttonOf("previous patch"), *next = l.buttonOf("next patch");
    if (!box || !patch || !rhythm || !init || !prev || !next) return check(false, "the patch box's switch and buttons");
    box->refresh();   // still the patch box's checks' own project, of 001 to 006
    check(!rhythm->isEnabled() && rhythm->getTooltip().contains("no Rhythm Kit"),
          "RHYTHM should be grey where the project has no kit, and say so");

    const ProjectPatches from = projectAt(writeKitProject(rom, work.getChildFile("BoxKits.prj")), "p00");
    browsePatch(p, patchNumbered(from, 1));
    const juce::String before = p.getPatchName();
    box->refresh();
    check(rhythm->isEnabled() && !rhythm->getToggleState() && patch->getToggleState() && init->isEnabled(),
          "with a kit in the project RHYTHM can be chosen, PATCH lit");
    const auto kitShown = [&](int kit) {
        const juce::String first = patchNameOfFile(patchNumbered(from, kitPatchNumber(kit, 0))).trim();
        const juce::String where = "BoxKits.prj, kit " + juce::String(kit) + " of 4";
        const bool lit = rhythm->getToggleState() && !patch->getToggleState();
        const bool said = saysText(l, kitLabel(kit) + "  " + first) && next->getTooltip() == where;
        check(PluginKits::playing(p) == kit && lit && said, "the box should show " + where.toStdString());
    };
    rhythm->onClick();
    kitShown(1);
    check(!prev->isEnabled() && next->isEnabled() && !init->isEnabled(), "at R01 ◀ and INIT should be grey, ▶ not");
    next->onClick();
    kitShown(2);
    check(prev->isEnabled() && !next->isEnabled(), "at R02 ▶ should be grey: the project has no R03 or R04");
    prev->onClick();
    kitShown(1);
    patch->onClick();
    check(PluginKits::playing(p) == 0 && p.getPatchName() == before && patch->getToggleState() && init->isEnabled(),
          "PATCH should go back to the patch before");
    check(encodesDone(p), "its waves");
}
