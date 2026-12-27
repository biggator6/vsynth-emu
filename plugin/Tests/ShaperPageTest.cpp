// VSynthEmuShaperTest's page (ShaperTest.h; v743; research/UI_DESIGN.md {#shaper-page}): the SHAPER page in an editor; the page
// in use is ShaperPlayTest.cpp's.
#include "EditorTest.h"
#include "ShaperTest.h"
#include "TestSnapshot.h"
#include "../Source/PluginPatchInit.h"
#include "../Source/PluginShaperIds.h"
#include "../Source/UiShaperControls.h"
#include "../Source/UiShaperPage.h"
#include <algorithm>
#include <memory>

namespace {
// Every template's controls made and laid out inside their cards: a read of the page by its setup, no patch loaded
void everyTemplateShown(const ShaperTestPage& t) {
    LayoutCheck layout(t.p);
    auto* page = shownPage<ShaperPage>(dynamic_cast<SynthEditor&>(*layout.ed), Blocks::kShaperPage, t.check);
    if (page == nullptr) return;
    for (const ShaperTemplate& each : everyTemplate(t.library)) {
        const std::vector<uint8_t> setup = t.library.update.read(*each.setup);
        t.p.apvts.state.setProperty("shaperSetup", juce::Base64::toBase64(setup.data(), setup.size()), nullptr);
        page->refresh();
        for (const ControlGrid* grid : { page->knobs(), page->switches() })
            t.check(grid != nullptr && grid->made() == kXtShaperControls, each.name.toStdString() + ": eight controls");
        layout.check(each.name);
    }
    t.check(layout.errors == 0, "the templates' controls should fit");
}

// The effects' knobs by the Type's own table, for every Type: rom.2's IDs among those the FX page has
void theEffects(const ShaperTestPage& t) {
    struct Block {
        const char* type;
        const std::vector<XtShaperEffect>& main;
    };
    const XtShaperLists& lists = t.library.lists;
    const std::array<Block, ShaperEffects::kRows> blocks { {
        { "fxMfxType", lists.mfx }, { "fxChoType", lists.chorus }, { "fxRevType", lists.reverb } } };
    for (size_t each = 0; each < blocks.size(); ++each)
        for (size_t type = 0; type < blocks[each].main.size(); ++type) {
            setParam(t.p, blocks[each].type, (float)type);
            t.page.refresh();
            const std::string what = std::string(blocks[each].type) + " " + std::to_string(type) + ", knob ";
            for (int k = 0; k < ShaperEffectRow::kKnobs; ++k) {
                const bool wanted = blocks[each].main[type].ids[(size_t)k] != kXtShaperNoAssign;
                const bool made = t.page.effects()->row((int)each).knob(k) != nullptr;
                t.check(made == wanted, what + std::to_string(k + 1));
            }
        }
    constexpr size_t kType = 1;
    setParam(t.p, blocks.front().type, (float)kType);
    t.page.refresh();
    const int id = lists.mfx[kType].ids.front();
    juce::Slider& dial = t.page.effects()->row(0).knob(0)->dial();
    dial.setValue(dial.getMaximum(), juce::sendNotificationSync);
    t.check(t.p.fxParam(id, 0) == juce::roundToInt(dial.getMaximum()), "an effect's knob should set its parameter");
    t.p.setFxParam(id, juce::roundToInt(dial.getMinimum()));
    t.page.refresh();
    t.check(juce::exactlyEqual(dial.getValue(), dial.getMinimum()), "and follow it, set elsewhere");
}

// A template with a switch that chooses the wave of an OSC past the first, and that OSC
std::optional<std::pair<ShaperPlace, int>> waveSwitch(const ShaperLibrary& library) {
    for (size_t g = 0; g < library.groups.size(); ++g)
        for (size_t i = 0; i < library.groups[g].templates.size(); ++i) {
            const auto setup = xtShaperSetup(library.update.read(*library.groups[g].templates[i].setup));
            for (const int row : setup.value_or(XtShaperSetup {}).switches)
                if (const auto osc = shaperWaveOsc(library.lists.switches[(size_t)row].id); osc.value_or(0) > 0)
                    return std::pair(ShaperPlace { (int)g, (int)i }, *osc);
        }
    return std::nullopt;
}

// Its box shows the wave playing, and another chosen plays
void theWaves(const ShaperTestPage& t) {
    const auto found = waveSwitch(t.library);
    t.check(found.has_value(), "some template should choose a wave");
    if (!found) return;
    const auto [at, osc] = *found;
    t.choose(at);
    auto* waves = dynamic_cast<ShaperWaves*>(t.page.switches()->control(shaperWaveKey(osc)));
    t.check(waves != nullptr, "a Wave Number should be a box of waves");
    if (waves == nullptr) return;
    const int other = waves->box().getSelectedItemIndex() == 0 ? 1 : 0;
    waves->box().setSelectedItemIndex(other, juce::sendNotificationSync);
    const juce::String playing = t.p.getLoadedFileName(osc);
    t.check(playing.startsWith(waves->box().getItemText(other)), "not the wave chosen: " + playing.toStdString());
}
} // namespace

void ShaperTestPage::choose(ShaperPlace at) const {
    page.groups().setSelectedItemIndex(at.group, juce::sendNotificationSync);
    page.templates().setSelectedItemIndex(at.index, juce::sendNotificationSync);
    check(PluginShaper::playing(p) == at, "a template chosen should play");
}

juce::String ShaperTestPage::knobParameter(int knob) const {
    const auto setup = PluginShaper::setup(p).value_or(XtShaperSetup {});
    const XtShaperControl& c = library.lists.knobs[(size_t)setup.knobs[(size_t)knob]];
    return shaperParameter(c.id, c.line).value_or(juce::String());
}

void shaperPageWithout(VSynthEmuProcessor& p, TestChecks& check) {
    SynthEditor ed(p);
    auto* page = shownPage<ShaperPage>(ed, Blocks::kShaperPage, check);
    if (page == nullptr) return;
    check(page->said().contains(PluginShaper::kUpdateName) && page->chooser().isVisible(),
          "with no update the page should say so and offer to choose it");
    check(!page->groups().isEnabled(), "and choose no template");
}

void shaperPageChecks(VSynthEmuProcessor& p, TestChecks& check, const juce::File& shots) {
    SynthEditor ed(p);
    auto* page = shownPage<ShaperPage>(ed, Blocks::kShaperPage, check);
    const auto library = PluginShaper::library();
    if (page == nullptr || !library) return;
    const ShaperTestPage t { p, check, *page, *library };
    check(!page->chooser().isVisible() && page->templates().isEnabled(), "with the update there is nothing to choose");
    t.choose(shaperPlaceOf(*library, "Hard Lead", "Rock Lead", check));
    if (shots != juce::File()) {
        shots.createDirectory();
        check(writeSnapshot(ed, shots.getChildFile("shaper.png")), "a picture should be written");
    }
    theEffects(t);
    theWaves(t);
    shaperPlayChecks(t);
    std::string why;
    check(initPatch(p, &why), "PATCH Init should load: " + why);
    page->refresh();
    check(page->knobs() == nullptr && page->templates().getSelectedItemIndex() < 0, "another patch clears the page");
    everyTemplateShown(t);
}
