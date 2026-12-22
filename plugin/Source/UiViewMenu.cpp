// The View menu's items (UiViewMenu.h, v719)
#include "UiViewMenu.h"
#include "UiWindowSize.h"
#include <cmath>

namespace ViewMenu {

namespace {
constexpr int kFirstSize = 1;      // 0 is a menu closed with nothing chosen
constexpr float kPercent = 100.0f;
constexpr float kNear = 0.002f;    // a window's width is whole pixels, so its scale is near a size's, not on it
}

juce::PopupMenu viewItems(float scale, float largest) {
    juce::PopupMenu menu;
    menu.addSectionHeader("Size");
    for (size_t i = 0; i < WindowSize::kPercents.size(); ++i) {
        const float at = (float)WindowSize::kPercents[i] / kPercent;
        menu.addItem(kFirstSize + (int)i, juce::String(WindowSize::kPercents[i]) + "%", at <= largest + kNear,
                     std::abs(at - scale) < kNear);
    }
    return menu;
}

std::optional<float> sizeAsked(int item) {
    const int at = item - kFirstSize;
    if (!juce::isPositiveAndBelow(at, (int)WindowSize::kPercents.size())) return std::nullopt;
    return (float)WindowSize::kPercents[(size_t)at] / kPercent;
}

}
