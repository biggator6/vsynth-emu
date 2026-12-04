// The WAVE page's events (UiWaveEdit.h, v481; the XT's SAMPLE Encode screen, the user's d-9): Current, the wave's
// events drawn, Current to the one before or after it, and an event added or deleted at Current, which the XT's own
// routines judge in the wave's encode (PluginWaveEdits::editEvent); v655 (the user's word, 2026-12-03): each edit drawn
// the moment it's made, an add a grey ▼ and a delete's ▼ gone, until the encode plays it or the XT refuses it
#include "UiWaveEdit.h"
#include "UiLook.h"
#include "UiParts.h"
#include <algorithm>
#include <utility>

void WaveEditView::setCurrent(long frame) {
    current_ = std::clamp(frame, 0L, std::max(0L, frames_ - 1));
    repaint();
}

// As the screen's 0x89516a00 and 0x89516a90 go: the first event past Current, else the last; the last before it, else
// the first
void WaveEditView::toEvent(bool after) {
    if (events_.empty()) return;
    long to = after ? events_.back() : events_.front();
    if (after) {
        const auto next = std::upper_bound(events_.begin(), events_.end(), current_);
        if (next != events_.end()) to = *next;
    } else {
        const auto at = std::lower_bound(events_.begin(), events_.end(), current_);
        if (at != events_.begin()) to = *(at - 1);
    }
    setCurrent(to);
}

void WaveEditView::addEvent() {
    PluginWaveEdits::editEvent(processor_, osc_, { true, (uint32_t)current_ });
    readEvents();   // v655: drawn at once
}

void WaveEditView::deleteEvent() {
    PluginWaveEdits::editEvent(processor_, osc_, { false, (uint32_t)current_ });
    readEvents();   // v655: gone at once
}

void WaveEditView::readEvents() {
    PluginEventsShown s = PluginWaveEdits::shown(processor_, osc_);
    events_ = std::move(s.played);
    added_ = std::move(s.added);
    deleted_ = std::move(s.deleted);
    repaint();
}

juce::Point<float> WaveEditView::eventAt(long frame) const {
    return { xOf(frame), wave().getY() + kMarkH / 2.0f };   // its top on the wave's (v484: the key's too)
}

// Each event a mark at the wave's top, as the XT's ▼, but those the session deletes (v655), and each added that the
// wave doesn't play yet a grey one; Current a thin line across the wave
void WaveEditView::paintEvents(juce::Graphics& g) const {
    const auto w = wave();
    const auto markAt = [&](long frame, Mark m) {
        const auto at = eventAt(frame);
        if (at.x >= w.getX() - kMarkW && at.x <= w.getRight() + kMarkW) paintMark(g, m, at);
    };
    for (const long e : events_)
        if (!std::binary_search(deleted_.begin(), deleted_.end(), e)) markAt(e, Mark::event);
    for (const long e : added_) markAt(e, Mark::pending);
    const float x = xOf(at(Point::current));
    Ui::fill(g, juce::Rectangle<float>(x, w.getY(), 1.0f, w.getHeight()).toNearestInt(), colourOf(Mark::current));
}
