// The Multi Step Modulator on the MODULATION page (UiMsm.h; UI step 4)
#include "UiMsm.h"
#include "PluginMsm.h"
#include "PluginMsmCc.h"
#include "UiLook.h"
#include "XtMsm.h"
#include <algorithm>

namespace {

constexpr int kTopH = Field::kHeight, kSwitchW = 84, kKeySyncW = 120, kMenuW = 62;
constexpr int kEndPoint = 4;   // the End Point among a track's settings
constexpr int kDestination = 7;   // and the Destination (v691)
constexpr float kFaint = 0.35f;   // a setting the track doesn't follow, as the steps past its End Point
// A track's eight settings' names, in the XT's order of their IDs (msmTrackFwId's 0…7)
const char* const kSettingNames[MsmTrack::kSettings] = { "On", "Loop", "Type", "Grid", "End Point", "Direction", "Zone",
                                                         "Destination" };

ControlGrid::Rows settingRows(int track) {
    ControlGrid::Rows rows;
    for (int i = 0; i < MsmTrack::kSettings; ++i)
        rows.push_back({ msmParamId(msmTrackFwId(track, i)), kSettingNames[i] });
    rows.push_back({ PluginMsmCc::idOf(track), "MIDI CC" });   // v691
    return rows;
}

juce::StringArray trackNames() {
    juce::StringArray names;
    for (int t = 0; t < MsmView::kTracks; ++t) names.add("TRACK " + juce::String(t + 1));
    return names;
}

// A track's 16 steps, each its number under it
ControlGrid::Rows stepRows(int track) {
    ControlGrid::Rows rows;
    for (int s = 0; s < MsmTrack::kSteps; ++s)
        rows.push_back({ msmParamId(msmTrackFwId(track, MsmTrack::kSettings + s)), juce::String(s + 1) });
    return rows;
}

}

MsmTrack::MsmTrack(Controls::State& state, int track)
    : track_(track), settings_(state, settingRows(track)), steps_(state, stepRows(track)),
      end_(state, { msmParamId(msmTrackFwId(track, kEndPoint)) }, [this] { dimPast(); }),
      cc_(state, { PluginMsmCc::idOf(track) }, [this] { showRouting(); }) {
    addAndMakeVisible(settings_);
    addAndMakeVisible(steps_);
    dimPast();
    showRouting();
}

juce::Component* MsmTrack::destination() const {
    return settings_.control(msmParamId(msmTrackFwId(track_, kDestination)));
}

// v691: the Destination faint while a MIDI CC takes the track, its tooltip saying which
void MsmTrack::showRouting() {
    const int cc = juce::roundToInt(cc_.value(0));
    auto* dest = dynamic_cast<Field*>(destination());
    if (dest == nullptr) return;
    dest->setAlpha(cc == 0 ? 1.0f : kFaint);
    dest->box().setTooltip(cc == 0 ? juce::String() : "MIDI CC " + juce::String(cc) + " takes this track from it");
}

// The steps after the End Point, which the track doesn't reach, drawn faint
void MsmTrack::dimPast() {
    const int end = juce::roundToInt(end_.value(0));
    for (int s = 0; s < steps_.made(); ++s) steps_.bar((size_t)s).setAlpha(s <= end ? 1.0f : kFaint);
}

XtMsmGraph MsmTrack::graph() const {
    XtMsmGraph g {};
    std::ranges::transform(steps_.values(), g.begin(), [](double v) { return juce::roundToInt(v); });
    return g;
}

void MsmTrack::putGraph(const XtMsmGraph& graph) {
    steps_.setValues({ graph.begin(), graph.end() });
}

// The settings across the top, then the steps across the rest
void MsmTrack::resized() {
    auto r = getLocalBounds();
    settings_.setBounds(r.removeFromTop(settings_.heightFor(r.getWidth())));
    r.removeFromTop(ControlGrid::kGap * 2);
    steps_.setBounds(r);
}

MsmView::MsmView(Controls::State& state)
    : state_(state), tabs_(trackNames(), { Look::sans(11.0f, "Bold", 0.06f), 0, 10 }),
      keySync_(state, msmParamId(kXtMsmFirstId + 1), "Key Sync") {
    Controls::toggle(on_, state, msmParamId(kXtMsmFirstId), attached_);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &tabs_, &menu_, &on_, &keySync_ })
        addAndMakeVisible(c);
    refused = [](const juce::String& title, const std::string& why) {
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon, title, juce::String(why));
    };
    menu_.getProperties().set(Look::editorsOwn, true);
    menu_.setTooltip("Edits the shown track's sixteen steps: reset, presets, copy, Hand Draw");
    menu_.onClick = [this] {
        graphMenu().showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&menu_));
    };
    for (int t = 0; t < kTracks; ++t) {
        tracks_[(size_t)t] = std::make_unique<MsmTrack>(state, t);
        addChildComponent(*tracks_[(size_t)t]);
    }
    setHandDraw(handDraw_);
    tabs_.onChoose = [this](int t) { showTrack(t); };
    showTrack(0);
}

void MsmView::showTrack(int t) {
    tabs_.choose(t);
    for (int i = 0; i < kTracks; ++i) tracks_[(size_t)i]->setVisible(i == tabs_.chosen());
}

// The tracks' tabs, the switch and Key Sync along the top; the shown track under them
void MsmView::resized() {
    auto r = getLocalBounds();
    auto top = r.removeFromTop(kTopH);
    keySync_.setBounds(top.removeFromRight(kKeySyncW));
    top.removeFromRight(ControlGrid::kGap);
    on_.setBounds(top.removeFromRight(kSwitchW).withTrimmedTop(kTopH - 24));
    top.removeFromRight(ControlGrid::kGap);
    menu_.setBounds(top.removeFromRight(kMenuW).withTrimmedTop(kTopH - 24));
    tabs_.setBounds(top.withTrimmedTop(kTopH - 24));
    r.removeFromTop(ControlGrid::kGap);
    for (const auto& t : tracks_) t->setBounds(r);
}
