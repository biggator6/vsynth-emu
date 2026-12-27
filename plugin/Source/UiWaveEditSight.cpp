// The WAVE page's points kept in sight as the wave is zoomed (UiWaveEdit.h, v689; the user's UI list for the next
// release, and their word of 2026-12-08: the handles "seem to work, but disappear when zoomed into the wave (necessary
// when doing fine editing)").  The wheel on a handle zooms about the handle, so it stays where it is; a point the window
// leaves is marked at the wave's edge on its side, an arrow outward in its handle's row and its mark's colour, and a
// press on the arrow moves the window, as wide as it is, to put the point in its middle.
#include "UiWaveEdit.h"
#include "UiParts.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace {

// The points with a handle or a line on the wave, each marked at the edge while the window leaves it
constexpr std::array<WaveEditView::Point, 7> kSighted { WaveEditView::Point::start,    WaveEditView::Point::fwdStart,
                                                        WaveEditView::Point::fwdEnd,   WaveEditView::Point::bwdStart,
                                                        WaveEditView::Point::bwdEnd,   WaveEditView::Point::editStart,
                                                        WaveEditView::Point::editEnd };
constexpr float kReachSq = 8.0f * 8.0f;   // a press this near an edge mark's middle is on it

} // namespace

float WaveEditView::zoomCentre(juce::Point<float> pos) const {
    const Point held = nearest(pos);
    return held == Point::none ? pos.x : xOf(at(held));
}

int WaveEditView::sideOf(Point p) const {
    const long f = at(p);
    if (f < first_) return -1;
    return f >= first_ + span_ ? 1 : 0;
}

std::optional<juce::Point<float>> WaveEditView::edgeMark(Point p) const {
    const int side = sideOf(p);
    if (frames_ <= 0 || side == 0) return std::nullopt;
    const auto w = wave();
    const float x = side < 0 ? w.getX() + kEdgeW / 2.0f : w.getRight() - kEdgeW / 2.0f;
    return juce::Point<float>(x, handle(p).y);
}

std::optional<WaveEditView::Point> WaveEditView::edgeAt(juce::Point<float> pos) const {
    std::optional<Point> best;
    long bestAway = 0;
    for (const Point p : kSighted) {
        const auto mark = edgeMark(p);
        if (!mark || mark->getDistanceSquaredFrom(pos) > kReachSq) continue;
        const long away = sideOf(p) < 0 ? first_ - at(p) : at(p) - (first_ + span_);
        if (best && away >= bestAway) continue;
        best = p;
        bestAway = away;
    }
    return best;
}

bool WaveEditView::pressedEdge(juce::Point<float> pos) {
    const auto p = edgeAt(pos);
    if (!p) return false;
    showPoint(*p);
    choose(*p);   // v729
    dragging_ = Point::none;
    scrolling_ = false;
    return true;
}

void WaveEditView::showPoint(Point p) {
    if (frames_ <= 0) return;
    first_ = std::clamp(at(p) - span_ / 2, 0L, std::max(0L, frames_ - span_));
    repaint();
}

// Each point off the window an arrow at the edge on its side, pointing out, in its mark's colour
void WaveEditView::paintEdges(juce::Graphics& g) const {
    for (const Point p : kSighted) {
        const auto mark = edgeMark(p);
        if (!mark) continue;
        const float out = sideOf(p) < 0 ? -1.0f : 1.0f;   // the arrow's tip, outward
        juce::Path arrow;
        arrow.addTriangle(mark->x - out * kEdgeW / 2.0f, mark->y - kEdgeH / 2.0f, mark->x - out * kEdgeW / 2.0f,
                          mark->y + kEdgeH / 2.0f, mark->x + out * kEdgeW / 2.0f, mark->y);
        Ui::fillPath(g, arrow, colourOf(markOf(p)));
    }
}
