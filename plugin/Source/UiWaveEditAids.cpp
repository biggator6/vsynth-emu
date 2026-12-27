// The WAVE page's view and the XT's SAMPLE screens' aids (UiWaveEdit.h, v729; HARDWARE_FIRMWARE.md {#sample-edit-aids}):
// the point they move, the last one pressed; Adjust and Zero Cross Search on it, which rom.2 runs (XtFwWaveAids); and
// Length Lock, on them and on a drag, whose other end moves as far (xtWaveLocked).
#include "UiWaveEdit.h"
#include "UiLook.h"
#include "UiParts.h"
#include "XtFwWaveAids.h"
#include <array>

namespace {
using Point = WaveEditView::Point;

// What each point is to the XT, in Point's order: its name, the screen that has it and which of that screen's it is,
// and its region's ends, the earlier first.  The backward loop starts at its later frame.  No name: no aid moves it
struct Aided {
    const char* name = nullptr;
    XtWaveScreen screen = XtWaveScreen::edit;
    XtWaveChosen chosen = XtWaveChosen::current;
    std::array<Point, 2> ends { Point::none, Point::none };
};
constexpr std::array<Point, 2> kForward { Point::fwdStart, Point::fwdEnd };
constexpr std::array<Point, 2> kBackward { Point::bwdStart, Point::bwdEnd };
constexpr std::array<Point, 2> kEdit { Point::editStart, Point::editEnd };
constexpr std::array<Aided, 9> kAided { {
    {},
    {},
    { "Loop Start", XtWaveScreen::forward, XtWaveChosen::start, kForward },
    { "Loop End", XtWaveScreen::forward, XtWaveChosen::end, kForward },
    { "Backward End", XtWaveScreen::backward, XtWaveChosen::end, kBackward },
    { "Backward Start", XtWaveScreen::backward, XtWaveChosen::start, kBackward },
    { "Edit Start", XtWaveScreen::edit, XtWaveChosen::start, kEdit },
    { "Edit End", XtWaveScreen::edit, XtWaveChosen::end, kEdit },
    { "Current", XtWaveScreen::edit, XtWaveChosen::current, {} },
} };
const Aided& aidedOf(Point p) {
    return kAided[static_cast<size_t>(p)];
}
} // namespace

const char* WaveEditView::chosenName() const {
    return aidedOf(chosen_).name;
}

void WaveEditView::choose(Point p) {
    if (!aidedOf(p).name || p == chosen_) return;
    chosen_ = p;
    repaint();
}

// The parameters a drag of `p` sets, their gestures begun or ended: with Length Lock on, its loop's two
void WaveEditView::gestures(Point p, bool begin) {
    for (const Point end : { p, locked_ ? otherEnd(p) : Point::none }) {
        const size_t i = watchedOf(end);
        if (i == kNone) continue;
        if (begin) watch_.begin(i);
        else watch_.end(i);
    }
}

WaveEditView::Point WaveEditView::otherEnd(Point p) {
    const auto& ends = aidedOf(p).ends;
    return p == ends[0] ? ends[1] : ends[0];
}

void WaveEditView::dragPoint(Point p, long frame) {
    const Aided& a = aidedOf(p);
    if (!locked_ || a.ends[0] == Point::none) return place(p, frame);
    const std::pair was { at(a.ends[0]), at(a.ends[1]) };
    placeRegion(a.ends, xtWaveLocked(was, p == a.ends[0], frame, std::max(0L, frames_ - 1)));
}

// Both ends put, the one the region moves towards first, so neither is held to where the other was
void WaveEditView::placeRegion(const std::array<Point, 2>& ends, std::pair<long, long> to) {
    const bool later = to.second > at(ends[1]);
    if (later) place(ends[1], to.second);
    place(ends[0], to.first);
    if (!later) place(ends[1], to.second);
}

// A backward loop of its own from here, the forward loop's until now
void WaveEditView::ownBackward() {
    if (!bwd_.backward)
        waveEditBackward(bwd_, (int)watch_.value(kLoopMode), (int)at(Point::fwdStart), (int)at(Point::fwdEnd));
}

bool WaveEditView::crossable() const {
    const auto wave = PluginWaveEdits::encoded(processor_, osc_);
    return frames_ > 0 && wave && wave->channels > 0 &&
           static_cast<long>(wave->samples.size()) == frames_ * wave->channels;
}

bool WaveEditView::aid(Aid which, bool earlier) {
    const Aided& a = aidedOf(chosen_);
    if (frames_ <= 0 || !processor_.hasRom()) return false;
    const XtWavePoints was { editFrom_, editTo_, at(Point::current),
                             { at(Point::fwdStart), at(Point::fwdEnd) }, { at(Point::bwdStart), at(Point::bwdEnd) },
                             frames_ - 1 };
    const XtWaveMove move { a.screen, a.chosen, earlier, locked_ };
    if (which == Aid::adjust) return takeAid(was, xtFwWaveAdjust(was, move));
    if (!crossable()) return false;
    const auto wave = PluginWaveEdits::encoded(processor_, osc_);
    return takeAid(was, xtFwWaveZeroCross(was, move, { wave->samples, wave->channels }));
}

// The points as the XT left them, those it moved put: a loop's as a drag of them would
bool WaveEditView::takeAid(const XtWavePoints& was, const std::optional<XtWavePoints>& now) {
    if (!now || *now == was) return false;
    if (now->forward != was.forward) {
        for (const Point p : kForward) watch_.begin(watchedOf(p));
        placeRegion(kForward, { now->forward[0], now->forward[1] });
        for (const Point p : kForward) watch_.end(watchedOf(p));
    }
    if (now->backward != was.backward) {
        ownBackward();
        placeRegion(kBackward, { now->backward[0], now->backward[1] });
        PluginWaveEdits::setBackward(processor_, osc_, bwd_);
    }
    editFrom_ = now->from;
    editTo_ = now->to;
    if (now->current != was.current) setCurrent(now->current);
    repaint();
    return true;
}

// The chosen point's handle ringed; Current, which has none, is named on the page's row
void WaveEditView::paintChosen(juce::Graphics& g) const {
    constexpr float kRingW = 13.0f, kRadius = 3.0f, kLine = 1.5f;
    if (chosen_ == Point::current || sideOf(chosen_) != 0) return;
    const auto ring = juce::Rectangle<float>(kRingW, kStrip - 1.0f).withCentre(handle(chosen_));
    Ui::outlineRounded(g, ring, Look::accent, kRadius, kLine);
}
