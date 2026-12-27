// PATCH Copy's and RHYTHM Copy's window (EditorTest.h, v736; research/UI_DESIGN.md {#patch-copy}), on the patch box's
// project of TestKits.h, each button and box through its own click or choice: Copy… in the box's menu; every part of it
// in the window, none over another; the boxes a part uses, and what is said where there is no such copy; a copy made
// and said, the panel on the zone or the key it went to; a kit's keys and the kits there are.  What a copy does is
// PatchCopyTest.cpp's.
#include "EditorTest.h"
#include "TestKits.h"
#include "../Source/PluginKitKeys.h"
#include "../Source/UiPatchBox.h"
#include "../Source/UiPatchCopy.h"

namespace {
using View = PatchCopyView;

void choose(juce::ComboBox& box, int place) { box.setSelectedItemIndex(place, juce::sendNotificationSync); }

void press(juce::Button& b) {
    b.setToggleState(true, juce::dontSendNotification);
    b.onClick();
}

struct CopyWindow {
    TestChecks& check;
    VSynthEmuProcessor& p;
    View view;
    int copies = 0;

    CopyWindow(TestChecks& c, VSynthEmuProcessor& processor, const ProjectPatches& from)
        : check(c), p(processor), view(processor, listedProject(from), [this] { ++copies; }) {}

    void part(XtCopyPart of) { press(view.partButton(of)); }
    // Execute, asked again once a load's waves are encoded
    void execute(const std::string& what) {
        const int was = copies;
        view.execute().onClick();
        if (copies == was && encodesDone(p)) view.execute().onClick();
        check(copies == was + 1 && view.said() == "Completed!", what + ": " + view.said().toStdString());
        check(encodesDone(p), what + ": its waves");
    }
};

void laidOut(CopyWindow& w) {
    for (int a = 0; a < w.view.getNumChildComponents(); ++a) {
        const auto one = w.view.getChildComponent(a)->getBounds();
        w.check(!one.isEmpty() && w.view.getLocalBounds().contains(one), "the copy window should hold each part");
        for (int b = 0; b < a; ++b)
            w.check(!one.intersects(w.view.getChildComponent(b)->getBounds()), "and none over another");
    }
}

void boxesUsed(CopyWindow& w) {
    for (int i = 0; i < static_cast<int>(kXtCopyParts); ++i) {
        const auto of = static_cast<XtCopyPart>(i);
        w.part(of);
        const std::string name = "part " + std::to_string(i);
        for (int other = 0; other < static_cast<int>(kXtCopyParts); ++other)
            w.check(w.view.partButton(static_cast<XtCopyPart>(other)).getToggleState() == (other == i),
                    name + " alone should be lit");
        for (const View::Box at : { View::kFromAt, View::kToAt })
            w.check(w.view.box(at).isEnabled() == xtCopyOfZone(of), name + ": its zone or key");
        for (const View::Box unit : { View::kFromUnit, View::kToUnit })
            w.check(w.view.box(unit).isEnabled() == xtCopyOfTwo(of), name + ": which of two");
        choose(w.view.box(View::kFrom), 0);
        w.check(w.view.execute().isEnabled() == xtCopyOfZone(of), name + " from what plays");
        w.check(xtCopyOfZone(of) || w.view.said().contains("choose another"), name + ": and why not");
        choose(w.view.box(View::kFrom), 1);
        w.check(w.view.execute().isEnabled(), name + " from another");
        const bool brings = w.view.said().contains("Step Modulator");
        w.check(brings == (of == XtCopyPart::arpeggio), name + ": the arpeggio brings the steps, and says so");
    }
    w.part(XtCopyPart::cosm);
    w.check(w.view.box(View::kToUnit).getItemText(1) == "COSM 2", "a COSM's two are COSMs");
    w.part(XtCopyPart::osc);
    w.check(w.view.box(View::kToUnit).getItemText(1) == "OSC 2", "an OSC's OSCs");
}

juce::PopupMenu::Item firstItem(const juce::PopupMenu& menu) {
    juce::PopupMenu::MenuItemIterator items(menu);
    return items.next() ? items.getItem() : juce::PopupMenu::Item();
}
} // namespace

void patchCopyViewChecks(LayoutCheck& l, VSynthEmuProcessor& p, const ProjectPatches& from, TestChecks& check) {
    constexpr int kToZone = 5, kKitTo = 30;   // places in the boxes
    PatchBox* box = l.firstOf<PatchBox>([](PatchBox&) { return true; });
    if (!box) return check(false, "the patch box");
    const auto copyItem = firstItem(box->projectMenu());
    check(copyItem.text == "Copy..." && copyItem.isEnabled && copyItem.action != nullptr, "Copy... heads the menu");

    CopyWindow patch(check, p, from);
    laidOut(patch);
    boxesUsed(patch);
    const juce::ComboBox& source = patch.view.box(View::kFrom);
    check(source.getNumItems() == 1 + from.patches.size(), "what plays, and each patch of the project");
    check(patch.view.box(View::kFromAt).getNumItems() == kXtZones, "sixteen zones");
    check(patch.view.box(View::kFromAt).getSelectedItemIndex() == p.panelZone(), "the panel's zone first");
    patch.part(XtCopyPart::tva);
    choose(patch.view.box(View::kFrom), 0);
    choose(patch.view.box(View::kToAt), kToZone);
    patch.execute("a TVA to zone 6");
    check(p.panelZone() == kToZone, "the panel on the zone copied to");
    CopyWindow next(check, p, from);
    check(next.view.box(View::kToAt).getSelectedItemIndex() == kToZone, "a window opened there begins on it");

    std::string why;
    const juce::File before(p.apvts.state["patchFile"].toString());
    check(PluginKits::load(p, from, 1, &why) && encodesDone(p), "a kit to copy in: " + why);
    CopyWindow kit(check, p, from);
    const juce::ComboBox& keys = kit.view.box(View::kToAt);
    check(keys.getNumItems() == kKitKeys && keys.getItemText(0) == "C2", "a kit's keys from C2");
    juce::ComboBox& kits = kit.view.box(View::kFrom);
    check(kits.getNumItems() == 1 + kKits && kits.isItemEnabled(kits.getItemId(2)), "what plays, and the four kits");
    check(!kits.isItemEnabled(kits.getItemId(kKits)), "a kit with no patch there grey");
    choose(kits, 1);
    kit.execute("R01's key");
    choose(kits, 2);
    choose(kit.view.box(View::kFromAt), 1);
    choose(kit.view.box(View::kToAt), kKitTo);
    kit.part(XtCopyPart::zone);
    kit.execute("R02's key onto a key");
    check(PluginKitKeys::current(p) == kKitFirstKey + kKitTo, "the panel on the key copied to");
    check(p.loadPatch(before.existsAsFile() ? before : from.patches.getFirst()) && encodesDone(p), "a patch again");
    box->refresh();
}
