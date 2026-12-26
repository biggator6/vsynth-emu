// The patch box's menu under the name and its arrows' steps (UiPatchBox.h; v738, out of UiPatchBox.cpp as they stood when
// the categories came): Copy…, the playing patch's Category, the category browsed by, then the project's patches or,
// in Rhythm mode, its kits, as patchLister has them.  With a category browsed by, the patches of others aren't listed
// and the arrows pass over them; the whole project stays Copy…'s to choose from.
#include "PluginPatchCategory.h"
#include "UiPatchBox.h"
#include "UiPatchCategory.h"

void PatchBox::giveCategory(int category) {
    std::string why;
    const bool done = PluginPatchCategory::give(processor_, category, &why);
    said(done, "Category not set", why);
}

void PatchBox::showCategory(std::optional<int> category) {
    PluginPatchCategory::show(processor_, category);
    refresh();
}

// Listed again even under the same file: the patch saved may be of another category now
void PatchBox::followSaved(const juce::File& file) {
    processor_.compare().stop();   // v739
    processor_.apvts.state.setProperty(modePatches(mode_).browsedKey, file.getFullPathName(), nullptr);
    browsed_ = juce::File();
    refresh();
}

// The patch's Category, beside its name; and the category whose patches alone are browsed
void PatchBox::addCategories(juce::PopupMenu& menu) {
    const juce::Component::SafePointer<PatchBox> box(this);
    const std::optional<int> own = PluginPatchCategory::playing(processor_);
    const auto gives = categoryMenu(own, [box](juce::PopupMenu::Item& item, int category) {
        item.action = [box, category] {
            if (box != nullptr) box->giveCategory(category);
        };
    });
    juce::PopupMenu shows;
    shows.addItem("All", true, !project_.category, [box] {
        if (box != nullptr) box->showCategory(std::nullopt);
    });
    const auto each = categoryMenu(project_.category, [box](juce::PopupMenu::Item& item, int category) {
        item.action = [box, category] {
            if (box != nullptr) box->showCategory(category);
        };
    });
    for (juce::PopupMenu::MenuItemIterator item(each); item.next();) shows.addItem(item.getItem());
    menu.addSubMenu("Category", gives, own.has_value());
    menu.addSubMenu("Browse category", shows, processor_.hasRom());
    menu.addSeparator();
}

juce::PopupMenu PatchBox::projectMenu() {
    const PatchLister& list = patchLister(rhythm());
    const std::optional<int> at = list.at(processor_, project_);
    juce::PopupMenu menu;
    if (mode_ == PluginMode::vsynth) addCopy(menu);
    if (mode_ == PluginMode::vsynth && !rhythm()) addCategories(menu);
    menu.addSectionHeader(projectName(project_.project) + (rhythm() ? juce::String() : categoryWords(project_)));
    for (int i = 0; i < list.count(project_); ++i)
        if (rhythm() || list.here(project_, i))   // a kit that isn't there is listed grey, another category's patch not
            menu.addItem(i + 1, list.name(project_, i), list.here(project_, i), at == i);
    if (rhythm()) addKitTools(menu);
    return menu;
}

void PatchBox::showMenu() {
    if (!listed_) return;
    const PatchLister& list = patchLister(rhythm());
    const auto options = juce::PopupMenu::Options().withTargetComponent(&patchName_).withMaximumNumColumns(1);
    const juce::Component::SafePointer<PatchBox> box(this);
    projectMenu().showMenuAsync(options, [box, &list, shown = project_](int chosen) {
        if (box == nullptr || chosen <= 0) return;
        std::string why;
        const bool done = list.load(box->processor_, shown, chosen - 1, &why);
        box->said(done, kNotLoaded, why);
    });
}

void PatchBox::step(int by) {
    const PatchLister& list = patchLister(rhythm());
    const auto to = patchToward(list, project_, list.at(processor_, project_), by);   // v659: from none, ▶ the first
    if (!to) return;
    std::string why;
    const bool done = list.load(processor_, project_, *to, &why);
    said(done, kNotLoaded, why);
}
