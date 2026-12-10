// The WAVE page's events (UiWaveEdit.h, v481; the XT's SAMPLE Encode screen, the user's d-9): Current, the wave's
// events drawn, Current to the one before or after it, and an event added or deleted at Current, which the XT's own
// routines judge in the wave's encode (PluginWaveEdits::editEvent); v655 (the user's word, 2026-12-03): each edit drawn
// the moment it's made, an add a grey ▼ and a delete's ▼ gone, until the encode plays it or the XT refuses it; v657, a
// click on a ▼ puts Current on its frame
#include "UiWaveEdit.h"
#include "UiLook.h"
#include "UiParts.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

void WaveEditView::setCurrent(long frame) {
    current_ = std::clamp(frame, 0L, std::max(0L, frames_ - 1));
    repaint();
}

// As the screen's 0x89516a00 and 0x89516a90 go: the first event past Current, else the last (eventAfter); the last
// before it, else the first
void WaveEditView::toEvent(bool after) {
    if (events_.empty()) return;
    if (after) return setCurrent(eventAfter(current_));
    const auto at = std::lower_bound(events_.begin(), events_.end(), current_);
    setCurrent(at != events_.begin() ? *(at - 1) : events_.front());
}

// [FW 0x89516a00] The first event past `frame`, else the last; the events not empty
long WaveEditView::eventAfter(long frame) const {
    const auto next = std::upper_bound(events_.begin(), events_.end(), frame);
    return next != events_.end() ? *next : events_.back();
}

// [FW 0x8943dd5a] The Encode screen's PREVIEW: playing, a stop (0x894a58d0); else a start from Current to the event after
// it (0x8943e0b0), taken at the synth's next block.  The page greys it for a wave the ask can't hold (previewable)
void WaveEditView::preview() {
    XtPreviewAsk& ask = processor_.preview();
    if (previewing()) return ask.stop();
    if (previewable()) ask.start(osc_, current_, eventAfter(current_));
}

bool WaveEditView::previewable() const {
    return !events_.empty() && frames_ <= XtPreviewAsk::kMostFrames;
}

bool WaveEditView::previewing() const {
    return processor_.preview().osc() == osc_;
}

long WaveEditView::playingAt() const {
    return previewing() ? processor_.preview().place() : (long)processor_.modulation().frame(osc_);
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
    lite_ = s.lite;   // v657
    steps_ = std::move(s.steps);   // v690
    repaint();
}

juce::Point<float> WaveEditView::eventAt(long frame) const {
    return { xOf(frame), wave().getY() + kMarkH / 2.0f };   // its top on the wave's (v484: the key's too)
}

// Each event a mark at the wave's top, as the XT's ▼, but those the session deletes (v655), and each added that the
// wave doesn't play yet a grey one
std::vector<std::pair<long, WaveEditView::Mark>> WaveEditView::marks() const {
    std::vector<std::pair<long, Mark>> out;
    for (const long e : events_)
        if (!std::binary_search(deleted_.begin(), deleted_.end(), e)) out.emplace_back(e, Mark::event);
    for (const long e : added_) out.emplace_back(e, Mark::pending);
    return out;
}

// v657 (the user's word, 2026-12-04): a press on a ▼, or beside it by up to its width, in the band its height and a
// few pixels more at the wave's top
std::optional<long> WaveEditView::eventNear(juce::Point<float> pos) const {
    constexpr float kBandBelow = 4.0f;   // the band's pixels under a ▼'s point
    const auto w = wave();
    if (frames_ <= 0 || pos.y < w.getY() || pos.y > w.getY() + kMarkH + kBandBelow) return std::nullopt;
    std::optional<long> best;
    float reach = kMarkW;
    for (const auto& [frame, mark] : marks()) {
        const float d = std::abs(xOf(frame) - pos.x);
        if (d > reach) continue;
        reach = d;
        best = frame;
    }
    return best;
}

// The marks, each where it shows; Current a thin line across the wave
void WaveEditView::paintEvents(juce::Graphics& g) const {
    const auto w = wave();
    for (const auto& [frame, mark] : marks()) {
        const auto at = eventAt(frame);
        if (at.x >= w.getX() - kMarkW && at.x <= w.getRight() + kMarkW) paintMark(g, mark, at);
    }
    const float x = xOf(at(Point::current));
    Ui::fill(g, juce::Rectangle<float>(x, w.getY(), 1.0f, w.getHeight()).toNearestInt(), colourOf(Mark::current));
}
