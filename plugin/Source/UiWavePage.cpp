// D's WAVE page (UiWavePage.h, v479)
#include "UiWavePage.h"
#include "PluginParamIds.h"
#include "PluginStartOffset.h"
#include "PluginWaveEdit.h"
#include "UiLook.h"
#include "UiPages.h"
#include <algorithm>
#include <cmath>

namespace {

// The wave's line, the wave and the key (v484: the line taller for its buttons, the key's height out of the wave's)
// (v727: the edits' row's out of it too; v729: and the aids'; v730: 8 for the points' card's second row)
constexpr int kRowsH = SampleEditRow::kHeight + WaveAidsRow::kHeight + 2 * Look::gap;
constexpr int kInfoH = 22, kViewH = 304 - kRowsH, kKeyH = 16, kOscsW = 150, kButtonW = 76;
constexpr int kZoomW = 30, kFitW = 44, kLineGap = 4, kShownW = 250;   // the line's buttons and its readout
constexpr int kSaveW = 100;   // Save Wave's, the title line's widest (v489)
constexpr float kSwatchW = 10.0f, kSwatchGap = 6.0f, kItemGap = 18.0f;   // the key's
constexpr double kZoomStep = 2.0;   // - widens the window twice over, + narrows it to half
constexpr int kOscsGroup = 1005;   // the OSC buttons' radio group, after the FX page's 1004
// The points' card: each row an OSC's own parameter, made for each OSC by index (Params::oscId), and its name; Start
// Offset its own two knobs in front of them (v688, StartKnobs)
// (v730: Original Key too, the wave's Original Pitch, on the second row before Fine Tune and the backward Loop Mode)
const std::array<std::pair<juce::String, const char*>, 8> kPointRows { {
    { Params::kLoop, "Loop" }, { Params::kLoopMode, "Loop Mode" },
    { Params::kLoopStart, "Loop Start" }, { Params::kLoopEnd, "Loop End" }, { Params::kPlaybackMode, "Playback" },
    { Params::kEncodeType, "Encode" }, { Params::kEncodeDepth, "Depth" },   // v481: the events' depth, as the XT's screen
    { Params::kRootKey, "Original Key" },
} };

// v690: where NEXT NOTE goes in a points' grid: after Playback Mode's row, Start's two knobs in front of the rows
size_t nextNoteAt() {
    using Row = std::pair<juce::String, const char*>;
    const auto playback = std::ranges::find(kPointRows, Params::kPlaybackMode, &Row::first);
    return (size_t)(playback - kPointRows.begin()) + 2;
}

// The page's buttons in WavePage::Button's order: each its name, its width, whether it sits at the right of the wave's
// line (the view's zoom, v484) or on the title line (from the right, after OSC 1 and OSC 2), and what it does to the
// shown OSC's view, and (v657) when it can: the events' buttons only on a wave that plays events, not LITE, which
// has none (the wave's line says so)
struct ButtonDef {
    const char* name;
    int width;
    bool onLine;
    void (*act)(WaveEditView&);
    bool (*usable)(const WaveEditView&);
    bool changes = false;   // it changes the wave, or writes it (v727)
};
bool always(const WaveEditView&) {
    return true;
}
bool hasEvents(const WaveEditView& v) {
    return !v.events().empty();
}
constexpr std::array<ButtonDef, WavePage::kButtons> kButtonDefs { {
    { "Save Wave...", kSaveW, false, [](WaveEditView& v) { v.saveWave(); }, always, true },   // v489, the rightmost
    { "Revert", kButtonW, false, [](WaveEditView& v) { v.revert(); }, always, true },
    { "Truncate", kButtonW, false, [](WaveEditView& v) { v.truncate(); }, always, true },
    { "Delete", kButtonW, false, [](WaveEditView& v) { v.deleteEvent(); }, hasEvents, true },
    { "Add", kButtonW, false, [](WaveEditView& v) { v.addEvent(); }, hasEvents, true },
    { "Next Event", kButtonW, false, [](WaveEditView& v) { v.toEvent(true); }, hasEvents },
    { "Prev Event", kButtonW, false, [](WaveEditView& v) { v.toEvent(false); }, hasEvents },
    { "Preview", kButtonW, false, [](WaveEditView& v) { v.preview(); },   // v696, touched again to stop
      [](const WaveEditView& v) { return v.previewable(); } },
    { "-", kZoomW, true, [](WaveEditView& v) { v.zoomBy(kZoomStep); }, always },
    { "+", kZoomW, true, [](WaveEditView& v) { v.zoomBy(1.0 / kZoomStep); }, always },
    { "Fit", kFitW, true, [](WaveEditView& v) { v.fit(); }, always },
} };

juce::Font keyFont() {   // the key's names'
    return Look::sans(11.0f);
}

// A line's text set only when it changed: the timer's, each tick
void setText(juce::Label& l, const juce::String& now) {
    if (now != l.getText()) l.setText(now, juce::dontSendNotification);
}

} // namespace

// Left to right, each its swatch then its name, on whole pixels
std::vector<WaveKey::Item> WaveKey::items() const {
    const float mid = std::floor((float)getHeight() / 2.0f);
    std::vector<Item> out;
    float x = 0.0f;
    for (size_t m = 0; m < (size_t)WaveEditView::Mark::kMarks; ++m) {
        const auto mark = (WaveEditView::Mark)m;
        const juce::Point<float> swatch { x + kSwatchW / 2.0f, mid };
        x += kSwatchW + kSwatchGap;
        const float w = std::ceil(juce::GlyphArrangement::getStringWidth(keyFont(), WaveEditView::nameOf(mark)));
        out.push_back({ mark, swatch, { x, 0.0f, w + 2.0f, (float)getHeight() } });
        x += w + 2.0f + kItemGap;
    }
    return out;
}

void WaveKey::paint(juce::Graphics& g) {
    for (const Item& it : items()) {
        WaveEditView::paintMark(g, it.mark, it.swatch);
        Ui::drawText(g, WaveEditView::nameOf(it.mark), it.name.toNearestInt(), { keyFont(), Look::label });
    }
}

WavePage::WavePage(VSynthEmuProcessor& p)
    : processor_(p), edits_(p, [this]() -> WaveEditView& { return view(osc_); }),
      aids_(p, [this]() -> WaveEditView& { return view(osc_); }) {
    addAndMakeVisible(waveCard_);
    waveCard_.addAndMakeVisible(edits_);
    waveCard_.addAndMakeVisible(aids_);   // v729
    auto oscs = std::make_unique<Ui::Segmented>(juce::StringArray { "OSC 1", "OSC 2" }, kOscsGroup, Look::cards());
    oscs_ = &waveCard_.toTitle(std::move(oscs), kOscsW);
    oscs_->onChange = [this](int osc) { showOsc(osc); };
    for (size_t b = 0; b < kButtons; ++b) {
        const ButtonDef& d = kButtonDefs[b];
        auto made = std::make_unique<juce::TextButton>(d.name);
        made->onClick = [this, act = d.act] {
            act(*views_[(size_t)osc_]);
            refresh();   // the line says the window at once (v484)
        };
        buttons_[b] = made.get();
        if (!d.onLine) {
            waveCard_.toTitle(std::move(made), d.width);
            continue;
        }
        waveCard_.addAndMakeVisible(*made);
        onLine_[b] = std::move(made);
    }
    for (juce::Label* l : { &info_, &shown_ }) {
        l->setFont(Look::sans(11.0f));
        l->setColour(juce::Label::textColourId, Look::label);
        waveCard_.addAndMakeVisible(*l);
    }
    shown_.setJustificationType(juce::Justification::centredRight);
    waveCard_.addAndMakeVisible(key_);
    for (int osc = 0; osc < kOscs; ++osc) {
        views_[(size_t)osc] = std::make_unique<WaveEditView>(p, osc);
        waveCard_.addChildComponent(*views_[(size_t)osc]);
        ControlGrid::Rows rows;
        for (const auto& [row, name] : kPointRows) rows.push_back({ Params::oscId(osc, row), name });
        points_[(size_t)osc] = Pages::gridCard(p.apvts, "OSC " + juce::String(osc + 1) + " POINTS", rows);
        auto start = std::make_unique<StartKnobs>(p.apvts, osc);
        starts_[(size_t)osc] = start.get();
        auto& grid = dynamic_cast<ControlGrid&>(*points_[(size_t)osc]->body());   // gridCard's body is its grid
        grid.insert(0, std::move(start), Params::oscId(osc, Params::kStartOffset), StartKnobs::kCells,
                    StartKnobs::height());
        auto next = std::make_unique<NextEvent>(p, osc, *views_[(size_t)osc]);   // v690: after Playback Mode
        nexts_[(size_t)osc] = next.get();
        grid.insert(nextNoteAt(), std::move(next), {}, NextEvent::kCells, NextEvent::height());
        auto info = std::make_unique<WaveInfo>(p, *views_[(size_t)osc]);   // v730: the last
        infos_[(size_t)osc] = info.get();
        grid.insert((size_t)grid.made(), std::move(info), {}, WaveInfo::kCells, WaveInfo::height());
        addChildComponent(*points_[(size_t)osc]);
    }
    showOsc(0);
}

void WavePage::showOsc(int osc) {
    osc_ = juce::jlimit(0, kOscs - 1, osc);
    oscs_->setIndex(osc_);
    for (int k = 0; k < kOscs; ++k) {
        views_[(size_t)k]->setVisible(k == osc_);
        points_[(size_t)k]->setVisible(k == osc_);
    }
    refresh();
}

void WavePage::refresh() {
    WaveEditView& view = *views_[(size_t)osc_];
    view.refresh();
    starts_[(size_t)osc_]->setWave(view.frames(), (long)view.events().size());   // v688: Start's whole turn
    nexts_[(size_t)osc_]->refresh();   // v690: the step the next note plays
    infos_[(size_t)osc_]->refresh();   // v730
    setText(info_, says());
    setText(shown_, view.shown());
    edits_.refresh();   // v727
    aids_.refresh();    // v729
    const bool editing = processor_.sampleEdit().busy();   // v727: what would change the wave rests while an edit is made
    for (size_t b = 0; b < kButtons; ++b)   // v657
        buttons_[b]->setEnabled(kButtonDefs[b].usable(view) && !(editing && kButtonDefs[b].changes));
    buttons_[kPreview]->setToggleState(view.previewing(), juce::dontSendNotification);   // v696: lit while it plays
}

// What the wave is: its name, its length in time and samples, and what the session keeps of it besides its file (d-8)
juce::String WavePage::says() const {
    const juce::String osc = "OSC " + juce::String(osc_ + 1);
    if (!processor_.hasFileLoaded(osc_)) return osc + ": no wave loaded (Load... on its panel)";
    const long frames = views_[(size_t)osc_]->frames();
    const juce::String length = startOffsetText((int)std::min<long>(frames, kStartOffsetMax));
    juce::String s = processor_.getLoadedFileName(osc_) + "    " + length + ", " + juce::String(frames) + " samples";
    if (views_[(size_t)osc_]->lite()) s << "    LITE: no events to edit";   // v657: why the event buttons are grey
    if (frames > XtPreviewAsk::kMostFrames) s << "    too long to preview";    // v696: why Preview is
    const PluginWaveEdit edit = PluginWaveEdits::edit(processor_, osc_);
    const std::array<std::pair<bool, juce::String>, 4> keeps { {   // what isn't its file's (d-8)
        { edit.cut, "its cut (Revert for the file's)" },
        { edit.backward, "its own backward loop" },
        { !edit.events.empty(), juce::String((int)edit.events.size()) + " event edits" },   // v481
        { edit.fine.has_value(), "its own fine tune" },                                       // v730
    } };
    juce::StringArray kept;
    for (const auto& [has, name] : keeps)
        if (has) kept.add(name);
    if (!kept.isEmpty()) s << "    the session keeps " << kept.joinIntoString(", ");
    return s;
}

void WavePage::resized() {
    auto r = getLocalBounds().reduced(Look::inset);
    constexpr int kBodyH = kInfoH + kRowsH + kViewH + kKeyH + 2 * Look::gap;
    waveCard_.setBounds(r.removeFromTop(waveCard_.heightFor(kBodyH)));
    auto body = waveCard_.getLocalBounds().reduced(Card::kPad).withTrimmedTop(Card::kTitleH + Card::kGap);
    auto line = body.removeFromTop(kInfoH);
    for (size_t b = kButtons; b-- > 0;) {   // the zoom's from the right: -, + and Fit as the table has them
        if (!onLine_[b]) continue;
        onLine_[b]->setBounds(line.removeFromRight(kButtonDefs[b].width));
        line.removeFromRight(kLineGap);
    }
    shown_.setBounds(line.removeFromRight(kShownW));
    info_.setBounds(line);
    body.removeFromTop(Look::gap);
    edits_.setBounds(body.removeFromTop(SampleEditRow::kHeight));
    body.removeFromTop(Look::gap);
    aids_.setBounds(body.removeFromTop(WaveAidsRow::kHeight));
    body.removeFromTop(Look::gap);
    key_.setBounds(body.removeFromBottom(kKeyH));
    body.removeFromBottom(Look::gap);
    for (auto& v : views_) v->setBounds(body);
    r.removeFromTop(Look::gap);
    for (auto& c : points_) Pages::stack({ c.get() }, r, false);
}
