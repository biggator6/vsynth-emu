// The window's size, kept and fitted to a screen (UiWindowSize.h, v719)
#include "UiWindowSize.h"
#include "PluginAppFolder.h"
#include "UiLook.h"

namespace WindowSize {

float kept() {
    const double was = appSettings()->getDoubleValue(kKey, 1.0);
    return juce::jlimit(Look::minScale, Look::maxScale, (float)was);
}

void keep(float scale) {
    keepSetting(kKey, juce::String(scale, 4));
}

float fitting(float scale, juce::Rectangle<int> screen, int drawnH) {
    if (screen.isEmpty()) return scale;
    const float across = (float)screen.getWidth() / (float)Look::width;
    const float down = (float)screen.getHeight() / (float)drawnH;
    return juce::jmax(Look::minScale, juce::jmin(scale, across, down));
}

juce::Rectangle<int> screenHere() {
    const juce::Desktop& desktop = juce::Desktop::getInstance();
    const auto* display = desktop.getDisplays().getDisplayForPoint(juce::Desktop::getMousePosition());
    return display != nullptr ? display->userArea : juce::Rectangle<int>();
}

}
