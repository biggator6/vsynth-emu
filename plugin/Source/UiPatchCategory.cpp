// The categories as a menu: see UiPatchCategory.h (v738).
#include "UiPatchCategory.h"
#include "XtPatchCategory.h"

juce::PopupMenu categoryMenu(std::optional<int> ticked, const CategoryWire& wire) {
    juce::PopupMenu menu;
    int category = 0;
    for (const std::string& name : xtPatchCategoryNames()) {
        juce::PopupMenu::Item item { juce::String(name) };
        item.isTicked = ticked == category;
        wire(item, category++);
        menu.addItem(std::move(item));
    }
    return menu;
}
