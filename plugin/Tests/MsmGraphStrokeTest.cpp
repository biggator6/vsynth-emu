// VSynthEmuMsmGraphTest's Hand Draw (MsmGraphTest.h; v742), each press on the component the mouse would reach: a
// stroke's bars, those it jumps over too, as one gesture; a right-click's MIDI learn, the wheel and the
// double-click under it; off, each bar its own again.
#include "MsmGraphTest.h"
#include <algorithm>

namespace {
constexpr int kBar = 5;

// What the mouse reaches at a bar's middle, `height` of the way up it
struct Reached {
    juce::Component* c = nullptr;
    juce::Point<float> at;
};
Reached reach(const MsmCard& c, int step, float height) {
    juce::Slider& bar = c.view.track(c.view.shown()).bars().bar((size_t)step);
    const juce::Point<float> p((float)bar.getWidth() / 2, (float)bar.getHeight() * (1.0f - height));
    const auto at = c.ed.drawing().getLocalPoint(&bar, p);
    juce::Component* under = c.ed.drawing().getComponentAt(at);
    return { under, under != nullptr ? under->getLocalPoint(&c.ed.drawing(), at) : at };
}

// Within one of each other: a pixel is less than a step's unit, but not a whole one's
bool near(const Graph& a, const Graph& b) {
    return std::ranges::equal(a, b, [](int x, int y) { return std::abs(x - y) <= 1; });
}

void aStroke(const MsmCard& c) {
    const int track = c.view.shown();
    const Reached from = reach(c, 2, 0.25f), far = reach(c, 10, 0.75f), back = reach(c, 8, 1.0f);
    juce::Component& row = c.view.track(track).bars();
    if (from.c != &row || far.c != &row) return c.check(false, "with Hand Draw on, a press should reach the row");
    c.put(track, {});
    const HeardSteps heard(c.p, track);
    row.mouseDown(LayoutCheck::mouseAt(row, from.at, from.at));
    Graph want {};
    want[2] = -31;
    c.check(near(c.steps(track), want) && c.steps(track)[2] != 0, "a press sets the bar under it alone");
    row.mouseDrag(LayoutCheck::mouseAt(row, far.at, from.at, {}, true));
    for (int s = 2; s <= 10; ++s) want[(size_t)s] = juce::roundToInt(-31.5 + 63.0 * (s - 2) / 8);
    c.check(near(c.steps(track), want), "a stroke from step 3 to step 11 at once fills those between along its line");
    c.check(heard.open == 9 && heard.begun == 9, "each bar's gesture open, once, while the stroke lasts");
    row.mouseDrag(LayoutCheck::mouseAt(row, back.at, from.at, {}, true));
    want[9] = 47;
    want[8] = 63;
    const Graph drawn = c.steps(track);
    c.check(near(drawn, want), "and back over bars it had set");
    row.mouseUp(LayoutCheck::mouseAt(row, back.at, from.at, {}, true));
    c.check(heard.open == 0 && heard.spans == 1 && heard.begun == 9 && heard.loose == 0, "one gesture to the host");
    row.mouseDrag(LayoutCheck::mouseAt(row, from.at, from.at, {}, true));
    c.check(c.steps(track) == drawn, "nothing drawn after the release");
}

void theBarsOwn(const MsmCard& c) {
    const int track = c.view.shown();
    const juce::String id = stepParam(track, kBar);
    const Reached on = reach(c, kBar, 0.9f);
    c.put(track, kDrawnGraph);
    LayoutCheck::rightClick(*on.c, c.ed.learnMenus());
    c.check(c.steps(track) == kDrawnGraph, "a right-click draws nothing");
    const auto right = LayoutCheck::mouseAt(*on.c, on.at, on.at, LayoutCheck::rightButton);
    on.c->mouseDown(right);
    c.check(MidiLearn::learnsFor(*on.c) == id, "and learns for the bar under it");
    on.c->mouseUp(right);
    juce::MouseWheelDetails wheel {};
    wheel.deltaY = 0.2f;
    on.c->mouseWheelMove(LayoutCheck::mouseAt(*on.c, on.at, on.at), wheel);
    Graph want = kDrawnGraph;
    c.check(c.steps(track)[kBar] > want[kBar], "the wheel moves the bar under it");
    want[kBar] = c.steps(track)[kBar];
    c.check(c.steps(track) == want, "and no other");
    on.c->mouseDoubleClick(LayoutCheck::mouseAt(*on.c, on.at, on.at));
    want[kBar] = 0;
    c.check(c.steps(track) == want, "a double-click puts it back to 0");
}

void handDrawOff(const MsmCard& c) {
    const auto ticked = [&c] {
        const auto item = itemAt(c.view.graphMenu(), { "Hand Draw" });
        return item && item->isTicked;
    };
    c.check(ticked(), "Hand Draw is on as the card opens, as the XT's");
    c.choose({ "Hand Draw" });
    c.check(!ticked(), "and turned off");
    for (int t = 0; t < MsmView::kTracks; ++t) {
        c.view.showTrack(t);
        juce::Slider& bar = c.view.track(t).bars().bar(kBar);
        c.check(reach(c, kBar, 0.5f).c == &bar, "off, a press reaches the bar itself, on every track");
    }
    c.choose({ "Hand Draw" });
    c.check(ticked(), "and on again");
}
} // namespace

void strokeChecks(const MsmCard& c) {
    aStroke(c);
    theBarsOwn(c);
    handDrawOff(c);
}
