// VSynthEmuShaperTest's page in use (ShaperTest.h; v743; research/UI_DESIGN.md {#shaper-page}): the pad's moves and its
// gestures as a host hears them, the steps through the templates, a knob named by its OSC's wave, Rhythm mode's refusal.
#include "LayoutCheck.h"
#include "ShaperTest.h"
#include "../Source/PluginKit.h"
#include "../Source/PluginParamIds.h"
#include "../Source/PluginProject.h"
#include "../Source/UiShaperPage.h"
#include <algorithm>

namespace {
// Every parameter's moves and gestures, in the order they come
struct HeardPad : juce::AudioProcessorListener {
    explicit HeardPad(VSynthEmuProcessor& p) : processor(p) { p.addListener(this); }
    ~HeardPad() override { processor.removeListener(this); }
    void audioProcessorParameterChanged(juce::AudioProcessor*, int index, float) override {
        moved.push_back(index);
        loose += std::ranges::find(open, index) == open.end() ? 1 : 0;
    }
    void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin(juce::AudioProcessor*, int index) override {
        open.push_back(index);
        ++begun;
    }
    void audioProcessorParameterChangeGestureEnd(juce::AudioProcessor*, int index) override { std::erase(open, index); }
    VSynthEmuProcessor& processor;
    std::vector<int> moved, open;
    int begun = 0, loose = 0;
};

// The first pad that moves two knobs, alone on, both at their least; `corner` its inner part's foot at the left
struct TriedPad {
    XtShaperPadSetup setup;
    XtShaperPad pad;
    size_t which;
    juce::String x, y;
    XtShaperPoint corner;
};

std::optional<TriedPad> padToTry(const ShaperTestPage& t) {
    ShaperPadView& view = t.page.pad();
    const auto setup = PluginShaper::setup(t.p).value_or(XtShaperSetup {});
    const auto both = [](const XtShaperPadSetup& s) { return s.x && s.y && *s.x != *s.y && s.xMax != s.xMin; };
    const auto at = std::ranges::find_if(setup.pads, both);
    t.check(at != setup.pads.end(), "the template should have a pad to try");
    if (at == setup.pads.end()) return std::nullopt;
    const auto which = (size_t)(at - setup.pads.begin());
    for (int i = 0; i < kXtShaperPads; ++i) {
        t.page.padSwitch(i).setToggleState(i == (int)which, juce::sendNotificationSync);
        t.check(view.on(i) == (i == (int)which), "XY's button should turn its pad on and off");
    }
    const juce::String x = t.knobParameter(*at->x), y = t.knobParameter(*at->y);
    setParam(t.p, x, (float)at->xMin);
    setParam(t.p, y, (float)at->yMin);
    view.refresh();
    const XtShaperPad pad = view.pads().pad[which];
    const int in = pad.flipped() ? kXtShaperPadSize - kXtShaperPadInner : 0;
    return TriedPad { *at, pad, which, x, y, { pad.left() + in + 2, pad.top() + in + kXtShaperPadInner - 2 } };
}

// The rims set one knob, the inner part both by how far a finger moves
void padMoves(const ShaperTestPage& t) {
    const auto tried = padToTry(t);
    if (!tried) return;
    ShaperPadView& view = t.page.pad();
    const XtShaperPadSetup& s = tried->setup;
    view.press(tried->corner);
    t.check(paramValue(t.p, tried->x) == (float)s.xMin, "a press inside moves nothing yet");
    view.drag({ tried->corner.x + kXtShaperPadInner - 4, tried->corner.y - kXtShaperPadInner / 2 });
    const float across = (paramValue(t.p, tried->x) - (float)s.xMin) / (float)(s.xMax - s.xMin);
    const float up = (paramValue(t.p, tried->y) - (float)s.yMin) / (float)(s.yMax - s.yMin);
    t.check(across > 0.9f && up > 0.4f && up < 0.6f, "a drag across and half way up should move both knobs so");
    view.lift();
    t.check(!view.pads().pad[tried->which].held(), "a finger lifted lets the pad go");
    const int rim = tried->pad.top() + (tried->pad.flipped() ? 2 : kXtShaperPadSize - 2);
    const float still = paramValue(t.p, tried->y);
    view.press({ tried->corner.x - 1, rim });
    view.lift();
    t.check(std::abs(paramValue(t.p, tried->x) - (float)s.xMin) <= 2.0f && paramValue(t.p, tried->y) == still,
            "the X rim's left end sets X alone to its least");
    setParam(t.p, tried->x, (float)s.xMax);   // elsewhere, before the page has looked again
    view.press(tried->corner);
    view.drag({ tried->corner.x + kXtShaperPadInner / 4, tried->corner.y });
    view.lift();
    t.check(paramValue(t.p, tried->x) == (float)s.xMax, "a drag should go on from the knob as it stands");
}

// A drag inside: a gesture each knob, open from its first move to the finger's lift, Y's before X's
void gestures(const ShaperTestPage& t) {
    const auto tried = padToTry(t);
    if (!tried) return;
    ShaperPadView& view = t.page.pad();
    HeardPad heard(t.p);
    view.press(tried->corner);
    for (const int step : { 20, 40 }) view.drag({ tried->corner.x + step, tried->corner.y - step });
    const int x = t.p.apvts.getParameter(tried->x)->getParameterIndex();
    const int y = t.p.apvts.getParameter(tried->y)->getParameterIndex();
    t.check(heard.moved == std::vector<int> { y, x, y, x }, "each move should send Y, then X, and nothing else");
    t.check(heard.begun == 2 && heard.open.size() == 2 && heard.loose == 0, "a knob's moves should be one gesture");
    view.lift();
    t.check(heard.open.empty(), "a finger lifted should close the gestures");
    view.drag(tried->corner);
    t.check(heard.moved.size() == 4, "a finger that is up moves nothing");
}

// The arrows: past a group's last template the next group's first, back again, and still at the list's end
void steps(const ShaperTestPage& t) {
    const std::vector<juce::TextButton*> buttons = LayoutCheck::allOf<juce::TextButton>(t.page);
    const auto press = [&](const char* text, ShaperPlace want) {
        const auto b = std::ranges::find_if(buttons, [text](auto* each) { return each->getButtonText() == text; });
        t.check(b != buttons.end(), std::string("no button ") + text);
        if (b == buttons.end()) return;
        (*b)->onClick();
        t.check(PluginShaper::playing(t.p) == want, std::string(text) + " should step");
        const ShaperPlace shown { t.page.groups().getSelectedItemIndex(), t.page.templates().getSelectedItemIndex() };
        t.check(shown == want, "the boxes should follow a step");
    };
    const auto lastOf = [&](int group) { return (int)t.library.groups[(size_t)group].templates.size() - 1; };
    t.choose({ 0, lastOf(0) });
    press(">", { 1, 0 });
    press("<", { 0, lastOf(0) });
    press("<", { 0, lastOf(0) - 1 });
    const int end = (int)t.library.groups.size() - 1;
    t.choose({ end, lastOf(end) });
    press(">", { end, lastOf(end) });
}

// The template and the names of a knob the XT calls by its OSC's analog wave
std::optional<std::pair<ShaperPlace, XtShaperLists::ByWave>> namedByWave(const ShaperLibrary& library) {
    for (size_t g = 0; g < library.groups.size(); ++g)
        for (size_t i = 0; i < library.groups[g].templates.size(); ++i) {
            const auto setup = xtShaperSetup(library.update.read(*library.groups[g].templates[i].setup));
            const auto knobs = setup.value_or(XtShaperSetup {}).knobs;
            for (const XtShaperLists::ByWave& w : library.lists.byWave)
                if (std::ranges::find(knobs, w.row) != knobs.end()) return std::pair(ShaperPlace { (int)g, (int)i }, w);
        }
    return std::nullopt;
}

// Another wave, another name
void namesByWave(const ShaperTestPage& t) {
    const auto found = namedByWave(t.library);
    t.check(found.has_value(), "some template should have a knob named by its wave");
    if (!found) return;
    const auto& [at, named] = *found;
    t.choose(at);
    constexpr std::array<std::pair<int, size_t>, 2> kWaves { { { 6, 0 }, { 11, 2 } } };   // [FW 0x8937cc80] wave, kind
    for (const auto& [wave, kind] : kWaves) {
        setParam(t.p, Params::oscId(named.osc, Params::kAnaWave), (float)wave);
        t.page.refresh();
        const juce::String want = juce::String(named.labels[kind]).trim();
        const auto labels = LayoutCheck::allOf<juce::Label>(*t.page.knobs());
        const auto called = [&want](juce::Label* each) { return each->getText() == want; };
        t.check(std::ranges::any_of(labels, called), "no knob is called " + want.toStdString());
    }
}

// Rhythm mode plays a kit's patches: a template is refused there, and said so on the page
void rhythm(const ShaperTestPage& t) {
    constexpr PluginMode kMode = PluginMode::vsynth;
    const ProjectPatches from = projectAt(factoryProject(kMode), modePatches(kMode).extension);
    std::string why;
    t.check(PluginKits::enter(t.p, from, &why), "RHYTHM should go in: " + why);
    t.check(!PluginShaper::load(t.p, {}, &why) && why.find("PATCH") != std::string::npos, "a kit should refuse one");
    t.page.refresh();
    t.page.groups().setSelectedItemIndex(1, juce::sendNotificationSync);
    t.page.templates().setSelectedItemIndex(0, juce::sendNotificationSync);
    t.check(t.page.said().contains("PATCH") && !PluginShaper::playing(t.p), "the page should say why");
    t.check(PluginKits::leave(t.p, from, &why), "PATCH should come back: " + why);
}
} // namespace

void shaperPlayChecks(const ShaperTestPage& t) {
    t.choose(shaperPlaceOf(t.library, "Hard Lead", "Rock Lead", t.check));
    padMoves(t);
    gestures(t);
    steps(t);
    namesByWave(t);
    rhythm(t);
}
