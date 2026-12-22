#pragma once
// The window's size as a scale of the drawing (v719; research/UI_DESIGN.md, "The window"): the sizes the View menu
// offers, the one kept for every project and plugin format in the plugin's settings (PluginAppFolder.h), and the
// largest that fits a screen, so a size kept on a large one opens whole on a small one.
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

namespace WindowSize {

inline constexpr std::array<int, 6> kPercents { 75, 100, 125, 150, 175, 200 };
inline constexpr const char* kKey = "windowScale";   // the setting's name

// The scale kept, inside the window's limits; 1 with none kept
float kept();
void keep(float scale);
// `scale`, or the largest under it at which a drawing `drawnH` high fits `screen`, never under the smallest; an empty
// screen (none known) limits nothing
float fitting(float scale, juce::Rectangle<int> screen, int drawnH);
// The screen the mouse is on, where the user has just opened the window, less the menu bar and the Dock
juce::Rectangle<int> screenHere();

}
