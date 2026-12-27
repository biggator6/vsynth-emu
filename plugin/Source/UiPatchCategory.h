#pragma once
// The sixteen categories as a menu (v738; research/UI_DESIGN.md {#patch-category}), the patch box's and the LIBRARY
// page's: each by its name, `ticked`'s ticked, `wire` giving each its ID or its action.  Empty with no firmware.
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <optional>

using CategoryWire = std::function<void(juce::PopupMenu::Item& item, int category)>;
juce::PopupMenu categoryMenu(std::optional<int> ticked, const CategoryWire& wire);
