// The View menu's items (UiViewMenu.h, v719)
#include "UiViewMenu.h"
#include "UiWindowSize.h"
#include <cmath>

namespace ViewMenu {

namespace {
constexpr int kFirstSize = 1;      // 0 is a menu closed with nothing chosen
constexpr int kFirstSkin = 101;    // past every size there could be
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
    menu.addSectionHeader("Skin");
    int item = kFirstSkin;
    for (const Skins::Skin& skin : Skins::all()) menu.addItem(item++, skin.name, true, &skin == &Skins::worn());
    return menu;
}

std::optional<float> sizeAsked(int item) {
    const int at = item - kFirstSize;
    if (!juce::isPositiveAndBelow(at, (int)WindowSize::kPercents.size())) return std::nullopt;
    return (float)WindowSize::kPercents[(size_t)at] / kPercent;
}

const Skins::Skin* skinAsked(int item) {
    const auto skins = Skins::all();
    const int at = item - kFirstSkin;
    return juce::isPositiveAndBelow(at, (int)skins.size()) ? &skins[(size_t)at] : nullptr;
}

}
