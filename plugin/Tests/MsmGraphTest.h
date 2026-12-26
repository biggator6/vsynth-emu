#pragma once
// VSynthEmuMsmGraphTest's rig (v742): the MSM card in an editor, its tracks' steps by their parameters, a menu's
// item found by its text and chosen by its own action, and what a host hears of an edit.  The menu's checks are
// MsmGraphTest.cpp's, Hand Draw's MsmGraphStrokeTest.cpp's.
#include "LayoutCheck.h"
#include "TestChecks.h"
#include "TestControls.h"
#include "../Source/PluginMsm.h"
#include "../Source/UiModPage.h"
#include <array>
#include <optional>

using Graph = std::array<int, kXtMsmGraphSteps>;
inline constexpr Graph kDrawnGraph = { -63, 5, 12, -7, 0, 31, 63, -40, 9, 1, -2, 3, 50, -51, 22, 17 };

inline juce::String stepParam(int track, int step) {
    return msmParamId(msmTrackFwId(track, MsmTrack::kSettings + step));
}

// A menu's item by its text's start, down its submenus ("Copy Graph", "From track 2"); none if one isn't there
inline std::optional<juce::PopupMenu::Item> itemAt(const juce::PopupMenu& menu, const juce::StringArray& path) {
    std::optional<juce::PopupMenu::Item> found;
    for (juce::PopupMenu level = menu; const juce::String& text : path) {
        found.reset();
        for (juce::PopupMenu::MenuItemIterator it(level); !found && it.next();)
            if (it.getItem().text.startsWith(text)) found = it.getItem();
        if (!found) return std::nullopt;
        level = found->subMenu ? *found->subMenu : juce::PopupMenu();
    }
    return found;
}

// A track's steps as a host hears them: each one's gestures, and whether any moved outside one
struct HeardSteps : juce::AudioProcessorParameter::Listener {
    HeardSteps(VSynthEmuProcessor& p, int track) {
        for (int s = 0; s < kXtMsmGraphSteps; ++s) params.push_back(p.apvts.getParameter(stepParam(track, s)));
        for (auto* a : params) a->addListener(this);
    }
    ~HeardSteps() override {
        for (auto* a : params) a->removeListener(this);
    }
    void parameterValueChanged(int, float) override { loose += open == 0 ? 1 : 0; }
    void parameterGestureChanged(int, bool starting) override {
        open += starting ? 1 : -1;
        begun += starting ? 1 : 0;
        spans += open == 0 ? 1 : 0;
    }
    std::vector<juce::RangedAudioParameter*> params;
    int open = 0, begun = 0, spans = 0, loose = 0;   // spans: the times every gesture had closed
};

struct MsmCard {
    VSynthEmuProcessor& p;
    TestChecks& check;
    SynthEditor& ed;
    MsmView& view;

    Graph steps(int track) const {
        Graph g {};
        for (int s = 0; s < kXtMsmGraphSteps; ++s)
            g[(size_t)s] = juce::roundToInt(paramValue(p, stepParam(track, s)));
        return g;
    }
    void put(int track, const Graph& g) const {
        for (int s = 0; s < kXtMsmGraphSteps; ++s) setParam(p, stepParam(track, s), (float)g[(size_t)s]);
    }
    std::array<Graph, MsmView::kTracks> all() const {
        std::array<Graph, MsmView::kTracks> a {};
        for (int t = 0; t < MsmView::kTracks; ++t) a[(size_t)t] = steps(t);
        return a;
    }
    void choose(const juce::StringArray& path) const {
        const auto item = itemAt(view.graphMenu(), path);
        const bool there = item && item->isEnabled && item->action;
        check(there, "MENU should offer " + path.joinIntoString(" > ").toStdString());
        if (there) item->action();
    }
    // `path` chosen: the shown track is then `want`, the others as they were, the host told of one edit
    void makes(const juce::StringArray& path, const Graph& want) const {
        const std::string what = path.joinIntoString(" > ").toStdString();
        auto wanted = all();
        const HeardSteps heard(p, view.shown());
        choose(path);
        wanted[(size_t)view.shown()] = want;
        check(all() == wanted, what + ": the shown track's steps alone, as it says");
        check(heard.open == 0 && heard.spans <= 1 && heard.loose == 0, what + ": one gesture to the host");
    }
};

// Hand Draw (MsmGraphStrokeTest.cpp)
void strokeChecks(const MsmCard& c);
