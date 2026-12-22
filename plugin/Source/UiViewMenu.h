#pragma once
// The View menu (v719), the page bar's View button's: the window's sizes (UiWindowSize.h), the one it is at ticked,
// those larger than the screen greyed, and the skins (v720; UiSkin.h), the one worn ticked.  The editor shows it and does what is chosen (SynthEditor::chooseView).
#include "UiSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <optional>

namespace ViewMenu {

// The menu at the window's scale, on a screen the window fits up to `largest`
juce::PopupMenu viewItems(float scale, float largest);
// The scale an item asks for; none for another item's number, or 0
std::optional<float> sizeAsked(int item);
// The skin an item asks for (v720); none for another item's number, or 0
const Skins::Skin* skinAsked(int item);

}
