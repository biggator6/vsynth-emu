#pragma once
// A timer that ticks only while its component is drawn: it and every parent up to the editor visible (v700, the Time
// Trip pad's).  JUCE's ComponentMovementWatcher listens to the component and each parent, so a page that hides the
// rack stops it, as hidden-under-a-layer-is-idle asks; drawn again, it ticks at once, so what was under shows its
// values as they stand, then at its rate.  Judged by the visible flags alone, not by isShowing's window, so a check
// with no window sees it start and stop.  A tick is its owner's to keep cheap: a read, and a repaint only on a change.
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

class ShowingTimer final : private juce::ComponentMovementWatcher, private juce::Timer {
public:
    ShowingTimer(juce::Component& c, int hz, std::function<void()> tick);
    ~ShowingTimer() override;
    bool ticking() const { return isTimerRunning(); }
    static bool drawn(const juce::Component& c);   // it and every parent visible

private:
    juce::Component& component_;
    const int hz_;
    std::function<void()> tick_;
    void update();
    void componentVisibilityChanged(juce::Component&) override { update(); }   // the component's or a parent's
    void componentVisibilityChanged() override {}
    void componentPeerChanged() override {}
    void componentMovedOrResized(bool, bool) override {}
    void timerCallback() override { tick_(); }
};
