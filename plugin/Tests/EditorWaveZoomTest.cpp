// VSynthEmuEditorTest's checks of the WAVE page's zoom and key (EditorTest.h; v484, the user's word of 2026-11-28):
// - Fit shows the whole wave and the line says so; + narrows the window to half about its middle, the middle's frame
//   kept, and - widens it back; + no closer than a frame a column; the line says the window each time;
// - the key names every mark, each name whole, and each mark is drawn in the colour the view draws it with, and the
//   forward loop's handles on the wave in the key's colour (the view drawn into an image); the marks to tell apart
//   each their own colour.
// - v689: the wheel at a handle keeps it where it is to a frame a column; the points the window leaves marked at its
//   edges in their colours, the one in it not, and a press on a mark bringing its point into view at the same zoom.
// The wheel zooms through the same routine as the buttons (WaveEditView::zoomAbout; wavePageChecks' wheel check).
#include "WavePageTest.h"
#include <array>

namespace {

using Point = WaveEditView::Point;
using Mark = WaveEditView::Mark;
constexpr int kWaveSeconds = 2;
constexpr long kWaveFrames = kWaveSeconds * 44100L;
constexpr int kPresses = 30;   // more than a 2-second wave's halvings to a frame a column
constexpr float kColumnSlack = 0.01f;   // a frame a column at the closest: the window as many frames as the wave's columns
const juce::String kWhole = "0.00 ms to 2.000 s of 2.000 s";

void press(WavePage& page, WavePage::Button b) {
    page.button(b).onClick();
}

void zooms(WavePage& page, WaveEditView& v, TestChecks& check) {
    press(page, WavePage::kFit);
    check(v.first() == 0 && v.span() == kWaveFrames, "Fit doesn't show the whole wave");
    check(page.shownText() == kWhole, "the line says " + page.shownText().toStdString());
    press(page, WavePage::kZoomIn);
    check(v.span() == kWaveFrames / 2, "+ doesn't halve the window: " + std::to_string(v.span()));
    check(std::abs(v.first() + v.span() / 2 - kWaveFrames / 2) <= 1, "+ moved the window's middle");
    check(page.shownText() == v.shown() && page.shownText() != kWhole, "the line doesn't say the narrowed window");
    press(page, WavePage::kZoomOut);
    check(v.first() == 0 && v.span() == kWaveFrames, "- doesn't widen the window back");
    for (int i = 0; i < kPresses; ++i) press(page, WavePage::kZoomIn);
    const float column = v.xOf(v.first() + 1) - v.xOf(v.first());
    check(std::abs(column - 1.0f) < kColumnSlack, "+ stops at " + std::to_string(column) + " columns a frame");
    const long closest = v.span();
    press(page, WavePage::kZoomIn);
    check(v.span() == closest, "+ went past a frame a column");
    press(page, WavePage::kFit);
    check(v.first() == 0 && v.span() == kWaveFrames && page.shownText() == kWhole,
          "Fit doesn't bring the wave back");
}

// The marks told apart by colour: the loop's handles, the Edit region's, Start, Current, the playhead (v485) and an
// event added not yet encoded (v655) each their own (an event's ▼ shares the Edit region's white, so the added one's
// is told from it; the backward loop is the loop's, faint)
void coloursApart(TestChecks& check) {
    const std::array<Mark, 6> apart { Mark::loop,    Mark::edit,    Mark::start,
                                      Mark::current, Mark::playing, Mark::pending };
    for (size_t i = 0; i < apart.size(); ++i)
        for (size_t j = i + 1; j < apart.size(); ++j)
            check(WaveEditView::colourOf(apart[i]) != WaveEditView::colourOf(apart[j]),
                  std::string("the key's ") + WaveEditView::nameOf(apart[i]) + " and " +
                      WaveEditView::nameOf(apart[j]) + " are one colour");
}

bool drawnIn(const juce::Image& shot, juce::Point<float> at, juce::Colour c) {
    const auto p = at.toInt();
    return shot.getBounds().contains(p) && shot.getPixelAt(p.x, p.y) == c;
}

void keyDrawn(WavePage& page, WaveEditView& v, TestChecks& check) {
    WaveKey& key = page.key();
    const auto items = key.items();
    check(key.isVisible() && items.size() == (size_t)Mark::kMarks, "the key doesn't show every mark");
    const juce::Image shot = key.createComponentSnapshot(key.getLocalBounds());
    for (const WaveKey::Item& it : items) {
        const std::string name = WaveEditView::nameOf(it.mark);
        check(!name.empty() && it.name.getRight() <= (float)key.getWidth(), "the key's '" + name + "' is cut");
        if (it.mark == Mark::backward) continue;   // faint: its colour over the card, not alone
        check(drawnIn(shot, it.swatch, WaveEditView::colourOf(it.mark)), "the key's '" + name + "' isn't its colour");
    }
    const juce::Image wave = v.createComponentSnapshot(v.getLocalBounds());
    for (const Point p : { Point::fwdStart, Point::fwdEnd })
        check(drawnIn(wave, v.handle(p), WaveEditView::colourOf(Mark::loop)),
              "the forward loop's handle isn't the key's Loop colour");
}

// v689 (the user's word, 2026-12-08: the handles "disappear when zoomed into the wave"): the wheel at the forward
// loop's start handle, zoomed in to a frame a column, keeps the handle in the window where it was
void wheelKeepsHandle(WavePage& page, WaveEditView& v, TestChecks& check) {
    constexpr long kLoopAt = kWaveFrames / 4;
    constexpr float kOff = 6.0f;   // the pointer this far right of the handle, within its reach
    constexpr int kNotches = 3;    // past a frame a column on a 2-second wave
    press(page, WavePage::kFit);
    WavePageTest::dragTo(v, Point::fwdStart, kLoopAt);
    const auto handle = v.handle(Point::fwdStart);
    const auto at = handle.translated(kOff, 0.0f);
    juce::MouseWheelDetails wheel {};
    wheel.deltaY = 1.0f;
    for (int n = 0; n < kNotches; ++n)
        v.mouseWheelMove(LayoutCheck::mouseAt(v, at, at), wheel);
    const long f = v.at(Point::fwdStart);
    const bool shown = f >= v.first() && f < v.first() + v.span();
    check(shown && std::abs(v.xOf(f) - handle.x) <= 1.0f,
          "the wheel at the loop's start handle left it at frame " + std::to_string(f) + ", the window " +
              std::to_string(v.first()) + " to " + std::to_string(v.first() + v.span()));
}

// v689: at that zoom the points the window leaves are marked at its edges: the loop's end, past it, on the right in
// the Loop colour (drawn), the Start Offset, before it, on the left, and the loop's start, in it, not; a press on the
// loop end's mark brings it into view at the same zoom
void edgesMarked(WavePage& page, WaveEditView& v, VSynthEmuProcessor& p, TestChecks& check) {
    setParam(p, Params::kStartOffset, 0.0f);
    const long span = v.span();
    const float middle = v.xOf(v.first() + span / 2);
    const auto end = v.edgeMark(Point::fwdEnd), start = v.edgeMark(Point::start);
    check(!v.edgeMark(Point::fwdStart) && end && start && end->x > middle && start->x < middle,
          "the points off the window marked at its edges on their sides, the one in it not");
    if (end) {
        const juce::Image shot = v.createComponentSnapshot(v.getLocalBounds());
        check(drawnIn(shot, *end, WaveEditView::colourOf(Mark::loop)),
              "the loop end's edge mark isn't the Loop colour");
        LayoutCheck::pressAt(v, *end);
        v.mouseUp(LayoutCheck::mouseAt(v, *end, *end));
    }
    const long f = v.at(Point::fwdEnd);
    check(f >= v.first() && f < v.first() + v.span() && v.span() == span,
          "a press on the loop end's mark brings it into view, the zoom kept");
    press(page, WavePage::kFit);
}

} // namespace

void waveZoomChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& folder, TestChecks& check) {
    auto* page = WavePageTest::pageWithWave(ed, p, folder, kWaveSeconds, check);
    if (page == nullptr) return;
    zooms(*page, page->view(0), check);
    wheelKeepsHandle(*page, page->view(0), check);
    edgesMarked(*page, page->view(0), p, check);
    keyDrawn(*page, page->view(0), check);
    coloursApart(check);
}
