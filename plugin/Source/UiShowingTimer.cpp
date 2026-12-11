// A timer that ticks only while its component is drawn (UiShowingTimer.h, v700)
#include "UiShowingTimer.h"

ShowingTimer::ShowingTimer(juce::Component& c, int hz, std::function<void()> tick)
    : juce::ComponentMovementWatcher(&c), component_(c), hz_(hz), tick_(std::move(tick)) {
    update();
}

ShowingTimer::~ShowingTimer() {
    stopTimer();
}

bool ShowingTimer::drawn(const juce::Component& c) {
    for (const juce::Component* at = &c; at != nullptr; at = at->getParentComponent())
        if (!at->isVisible()) return false;
    return true;
}

// Started or stopped as the component comes to be drawn or not: the watcher calls it on each visibility change and
// each change of parents (a hierarchy change reaches it as one)
void ShowingTimer::update() {
    const bool now = drawn(component_);
    if (now == isTimerRunning()) return;
    if (!now) {
        stopTimer();
        return;
    }
    tick_();
    startTimerHz(hz_);
}
