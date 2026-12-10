// VSynthEmuEditorTest's checks of what the WAVE page does about its events beyond the edits (v657, the user's "add all
// three ideas for wave page", 2026-12-04; WavePageTest.h names them, EditorWaveEventTest.cpp calls them):
// - the event buttons (Delete, Add, Next Event, Prev Event) usable on a wave that plays events, greyed on LITE, which
//   has none, the wave's line then saying why;
// - several edits judged in one encode counted on the status line, all taken, and a taken one with a refused one;
// - a click on a ▼ puts Current on its event exactly, a click under it on the frame there; Start's line, on the start
//   event at frame 0, gives the ▼'s band to the ▼.
#include "WavePageTest.h"
#include "../Source/PluginWaveEdit.h"
#include <array>

namespace WavePageTest {

namespace {
constexpr std::array<WavePage::Button, 5> kEventButtons { WavePage::kDeleteEvent, WavePage::kAddEvent,
                                                          WavePage::kNextEvent, WavePage::kPrevEvent,
                                                          WavePage::kPreview };   // v696
constexpr long kNarrow = 1323;   // an add this far before the next event is refused (EditorWaveEventTest.cpp)

std::string status(VSynthEmuProcessor& p) {
    return ": " + p.getStatusText().toStdString();
}

// Edits made one after another before the first encode ends, so the last encode judges them together
void editTogether(WavePage& page, VSynthEmuProcessor& p, long first, long second) {
    clickAt(page, WavePage::kAddEvent, first);
    clickAt(page, WavePage::kAddEvent, second);
    waitFor([&] { return !saysNow(p, "Encoding"); });
    page.refresh();
}

// A press released where it was, no drag between: a click
void clickOn(WaveEditView& v, juce::Point<float> at) {
    LayoutCheck::dragFrom(v, at, at);
}
} // namespace

void eventButtonsUsable(WavePage& page, bool usable, TestChecks& check) {
    const std::string wrong = usable ? " is greyed on a wave with events" : " isn't greyed on LITE";
    for (const WavePage::Button b : kEventButtons)
        check(page.button(b).isEnabled() == usable,
              "the event button " + page.button(b).getButtonText().toStdString() + wrong);
    check(page.said().contains("LITE: no events to edit") == !usable,
          "the wave's line doesn't say why the event buttons are greyed, or says it with none: " +
              page.said().toStdString());
}

void eventEditsSaid(WavePage& page, VSynthEmuProcessor& p, const std::vector<long>& found, TestChecks& check) {
    editTogether(page, p, (found[1] + found[2]) / 2, (found[2] + found[3]) / 2);
    check(saysNow(p, "2 event edits taken"), "two adds judged in one encode aren't counted" + status(p));
    editTogether(page, p, (found[3] + found[4]) / 2, found[4] - kNarrow);
    check(saysNow(p, "1 taken; Event Interval Too Narrow!"),
          "an add taken and one refused in one encode aren't said" + status(p));
}

void markClicked(WavePage& page, VSynthEmuProcessor& p, const std::vector<long>& found, TestChecks& check) {
    using Point = WaveEditView::Point;
    WaveEditView& v = page.view(0);
    const auto startWas = (float)v.at(Point::start);   // the page's checks before leave it where they moved it
    setParam(p, Params::kStartOffset, 0.0f);            // on the start event
    v.fit();
    v.setCurrent(0);
    const long event = found[3];
    const auto on = v.eventAt(event) + juce::Point<float>(2.0f, 0.0f);   // beside its middle, as a hand lands
    clickOn(v, on);
    check(v.at(Point::current) == event, "a click on a ▼ puts Current at " + std::to_string(v.at(Point::current)) +
                                             ", not its event's " + std::to_string(event));
    const juce::Point<float> under { on.x, v.handle(Point::start).y };   // the wave's middle
    clickOn(v, under);
    check(v.at(Point::current) == v.frameAt(under.x) && v.at(Point::current) != event,
          "a click under a ▼, off its band, still takes its event");
    const long start = v.at(Point::start);
    check(has(v.events(), start), "Start isn't on an event (" + std::to_string(start) + "), so its ▼ can't be tried");
    LayoutCheck::dragFrom(v, v.eventAt(start), { v.xOf(found[1]), v.eventAt(start).y });
    check(v.at(Point::start) == start, "a press on the start event's ▼ drags Start's line");
    setParam(p, Params::kStartOffset, startWas);
}

} // namespace WavePageTest
