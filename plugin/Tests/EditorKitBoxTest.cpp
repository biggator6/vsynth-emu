// The patch box in Rhythm mode (EditorTest.h, v732; research/UI_DESIGN.md {#patch-box}), on TestKits.h's project, which
// holds R01 and R02: RHYTHM grey in a project with no kit, its tooltip saying so; chosen, the box names the kit and says
// which of four it is; ▶ goes to R02 and greys there, R03 and R04 having no patch; PATCH goes back to the
// patch browsed before.  Each button pressed through its own click.
// The kit's tools (v735): Save…'s choices say which kits they are in place of, and write once the question is
// answered yes; the name is typed over the box's; INIT is the kit's; Delete takes a kit from the box's list.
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

// Each choice's label, a line each, a grey one's in brackets
std::string labelsOf(const std::vector<SaveChoice>& choices) {
    std::string all;
    for (const SaveChoice& c : choices) all += (c.enabled ? c.label : "(" + c.label + ")").toStdString() + "\n";
    return all;
}

struct BoxTools {
    LayoutCheck& l;
    VSynthEmuProcessor& p;
    TestChecks& check;
    PatchBox& box;
    juce::File project;
    ProjectPatches now() const { return projectAt(project, "p00"); }
    juce::String firstOf(int kit) const {
        return patchNameOfFile(patchNumbered(now(), kitPatchNumber(kit, 0))).trim();
    }
    bool shows(int kit, const juce::String& name) const {
        return PluginKits::playing(p) == kit && saysText(l, kitLabel(kit) + "  " + name);
    }
};

// At R01, of a project with R01 and R02: a tool's own effects are KitToolsTest.cpp's, its way there from the box here
void toolsChecks(const BoxTools& t) {
    constexpr int kTaken = 2, kEmpty = 3;
    const juce::String was = t.firstOf(kTaken);
    const std::string saves = labelsOf(t.box.kitSaves());
    const std::string want = "Save over R01\nSave as R02, in place of R02  " + was.toStdString()
                             + "\nSave as R03\nSave as R04\n";
    t.check(saves == want, "Save should offer the four kits: " + saves);
    juce::String asked;
    bool yes = false;
    t.box.ask = [&](const juce::String& question, const juce::String&, const std::function<void(bool)>& answer) {
        asked = question;
        answer(yes);
    };
    const auto save = [&t](int kit) { t.box.kitSaves()[(size_t)kit - 1].act(); };
    save(kTaken);
    t.check(asked.contains("R02's patches (498 to 502)"), "a kit in another's place should be asked about");
    t.check(PluginKits::playing(t.p) == 1 && t.firstOf(kTaken) == was, "and left with no yes");
    asked.clear();
    save(kEmpty);
    t.check(asked.isEmpty() && hasKit(t.now(), kEmpty), "an empty kit's number needs no question");
    t.check(t.shows(kEmpty, t.firstOf(kEmpty)), "the box should then show R03");

    t.box.beginNaming();
    auto* name = t.l.firstOf<Ui::Renamer>([](Ui::Renamer& r) { return r.isVisible(); });
    if (!name) return t.check(false, "the name's editor");
    name->setText("Boxed");
    name->onReturnKey();
    t.check(!name->isVisible() && t.shows(kEmpty, "Boxed"), "the name typed should be the kit's");
    yes = true;
    save(kEmpty);
    t.check(t.firstOf(kEmpty) == "Boxed", "and its file's once saved, not " + t.firstOf(kEmpty).toStdString());

    t.box.initialize();
    t.check(t.shows(kEmpty, "INIT PATCH"), "INIT should initialize the kit");

    t.box.discard = [](const juce::File& f) { return f.deleteFile(); };
    const std::string deletes = labelsOf(t.box.kitDeletes());
    t.check(deletes.starts_with("R01") && deletes.find("\nR03  Boxed\n(R04") != std::string::npos,
            "Delete should offer the kits there are: " + deletes);
    t.box.kitDeletes()[(size_t)kEmpty - 1].act();
    t.check(asked.contains("in the Trash"), "Delete should ask");
    t.check(!hasKit(t.now(), kEmpty) && hasKit(t.now(), 1), "and take R03 alone");
    const std::string after = labelsOf(t.box.kitDeletes());
    t.check(after.find("\n(R03") != std::string::npos, "and the box list the project again: " + after);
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
    check(!prev->isEnabled() && next->isEnabled() && init->isEnabled(), "at R01 ◀ should be grey, INIT and ▶ not");
    next->onClick();
    kitShown(2);
    check(prev->isEnabled() && !next->isEnabled(), "at R02 ▶ should be grey: the project has no R03 or R04");
    prev->onClick();
    kitShown(1);
    toolsChecks({ l, p, check, *box, from.project });
    patch->onClick();
    check(PluginKits::playing(p) == 0 && p.getPatchName() == before && patch->getToggleState() && init->isEnabled(),
          "PATCH should go back to the patch before");
    check(encodesDone(p), "its waves");
}
