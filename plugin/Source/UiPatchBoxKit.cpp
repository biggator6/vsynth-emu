// The patch box's tools in Rhythm mode (v735; UiPatchBox.h; research/UI_DESIGN.md {#patch-box}): what Save… offers for a
// kit, the name typed over the box's, and a kit's Delete.  Each goes by PluginKitTools and saveKit, and asks before it
// puts one kit in another's place or in the Trash.
#include "PluginKitTools.h"
#include "PluginProjectSave.h"
#include "UiPatchBox.h"
#include "UiPatchCopy.h"
#include "UiPatchRandom.h"

namespace {
// "R02's patches (498 to 502)"
juce::String patchesOf(int kit) {
    return kitLabel(kit) + "'s patches (" + juce::String(kitPatchNumber(kit, 0)) + " to "
           + juce::String(kitPatchNumber(kit, kKitPatches - 1)) + ")";
}
} // namespace

// The project's files are listed again whatever was browsed: a kit's save or delete changes them under the same one
void PatchBox::kitsChanged(bool done, const juce::String& title, const std::string& why) {
    constexpr int kNeverFollowed = -1;
    saves_ = kNeverFollowed;
    said(done, title, why);
}

void PatchBox::askThen(const juce::String& question, const juce::String& yes, std::function<void(PatchBox&)> act) {
    const juce::Component::SafePointer<PatchBox> box(this);
    ask(question, yes, [box, act = std::move(act)](bool sure) {
        if (sure && box != nullptr) act(*box);
    });
}

void PatchBox::saveKitAs(int kit) {
    std::string why;
    const bool done = saveKit(processor_, browsed_.getParentDirectory(), kit, &why);
    kitsChanged(done, "Kit not saved", why);
}

void PatchBox::deleteKit(int kit) {
    std::string why;
    const bool done = PluginKitTools::remove(project_.project, kit, &why, discard);
    kitsChanged(done, "Kit not deleted", why);
}

// A choice a kit of the project browsed, by what `choice` makes of its number and its name in the menu
std::vector<SaveChoice> PatchBox::forEachKit(const KitChoice& choice) {
    followBrowsed();
    const PatchLister& kits = patchLister(true);
    std::vector<SaveChoice> choices;
    for (int i = 0; i < kits.count(project_); ++i) choices.push_back(choice(i + 1, kits.name(project_, i)));
    return choices;
}

std::vector<SaveChoice> PatchBox::kitSaves() {
    return forEachKit([this](int kit, const juce::String& name) {
        const bool own = kit == PluginKits::playing(processor_), there = hasKit(project_.project, kit);
        const juce::String as = (own ? "Save over " : "Save as ") + kitLabel(kit);
        const juce::String question = "Replace " + patchesOf(kit) + " with the kit as it is now?";
        return SaveChoice { there && !own ? as + ", in place of " + name : as, true, [this, there, kit, question] {
            if (there) askThen(question, "Replace", [kit](PatchBox& box) { box.saveKitAs(kit); });
            else saveKitAs(kit);
        } };
    });
}

std::vector<SaveChoice> PatchBox::kitDeletes() {
    return forEachKit([this](int kit, const juce::String& name) {
        const bool can = PluginKitTools::whyKept(project_.project, kit).isEmpty();
        const juce::String question = "Put " + patchesOf(kit) + " in the Trash?";
        return SaveChoice { name, can, [this, kit, question] {
            askThen(question, "Delete", [kit](PatchBox& box) { box.deleteKit(kit); });
        } };
    });
}

void PatchBox::openCopy() {
    followBrowsed();
    const juce::Component::SafePointer<PatchBox> box(this);
    PatchCopyView::open(processor_, project_, patchName_, [box] {
        if (box != nullptr) box->refresh();
    });
}

void PatchBox::openRandom() {
    const juce::Component::SafePointer<PatchBox> box(this);
    PatchRandomView::open(processor_, patchName_, [box] {
        if (box != nullptr) box->refresh();
    });
}

// Copy… and Randomize… over the menu's patches or kits, where a long list doesn't hide it
void PatchBox::addCopy(juce::PopupMenu& menu) {
    const juce::Component::SafePointer<PatchBox> box(this);
    menu.addItem("Copy...", processor_.hasRom(), false, [box] {
        if (box != nullptr) box->openCopy();
    });
    menu.addItem("Randomize...", processor_.hasRom(), false, [box] {
        if (box != nullptr) box->openRandom();
    });
    menu.addSeparator();
}

void PatchBox::beginNaming() {
    renamer_.begin(patchName_.getBounds(), processor_.getPatchName().trim());
}

void PatchBox::nameKit(const juce::String& name) {
    std::string why;
    const bool done = PluginKitTools::name(processor_, name, &why);
    said(done, "Kit not named", why);
}

// The name's menu past its kits: Name…, and Delete with the kits again
void PatchBox::addKitTools(juce::PopupMenu& menu) {
    const juce::Component::SafePointer<PatchBox> box(this);
    juce::PopupMenu deletes;
    for (const SaveChoice& c : kitDeletes())
        deletes.addItem(c.label, c.enabled, false, [box, act = c.act] {
            if (box != nullptr) act();
        });
    menu.addSeparator();
    menu.addItem("Name...", [box] {
        if (box != nullptr) box->beginNaming();
    });
    menu.addSubMenu("Delete", deletes);
}
