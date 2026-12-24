// VSynthEmuEditorTest's checks of the VC-2's WAVES page (UiVc2WavesCard.h; v811): the session's library in its rows, its
// count on the title and the patch's own numbers marked; Preview asked for and stopped; each button lit where it can
// act; Copy, Move, Exchange and Delete through the page, what one would lose asked about first and kept on a no; a
// wave imported to the first empty number, and why the XT may leave it silent said; a file it can't take said; and
// everything waiting while rom.4 loads.
#include "EditorTest.h"
#include "TestControls.h"
#include "TestSnapshot.h"
#include "TestWave.h"
#include "Vc2WavesRig.h"
#include "../Source/UiVc2Kinds.h"
#include "../Source/UiVc2WavesCard.h"
#include <algorithm>

namespace {
constexpr int kFactoryWaves = 58, kEmpty = kFactoryWaves + 1, kFar = 100;   // [FW] the factory's, 1 to 58
constexpr int kPcm = 1;                                                     // [FW] OSC Type's value
constexpr const char *kTools[] = { "Copy", "Move", "Exchange" }, *kWaves[] = { "Preview", "Delete" };

struct WavesPage {
    Vc2WavesCard& card;
    VSynthEmuProcessor& p;
    TestChecks& check;
    bool answer = true;
    juce::String asked = {};

    Vc2WavesView& view() const { return card.view(); }
    std::string nameAt(int number) const { return view().list().rowOf(number).name; }
    std::string about() const { return view().about().toStdString(); }
    std::string change() const { return view().change().toStdString(); }
    juce::TextButton* button(const juce::String& name) const {
        const auto all = LayoutCheck::allOf<juce::TextButton>(card);
        const auto named = std::ranges::find(all, name, &juce::TextButton::getButtonText);
        check(named != all.end(), "the WAVES page should have " + name.toStdString());
        return named != all.end() ? *named : nullptr;
    }
    bool lit(const juce::String& name) const { return button(name) != nullptr && button(name)->isEnabled(); }
    void press(const juce::String& name) {
        asked = {};
        if (juce::TextButton* b = button(name)) b->onClick();
    }
    void at(int number, int other) {
        view().to().setSelectedId(other, juce::sendNotificationSync);
        view().list().choose(number);
    }
    // The change asked for loaded, and the page as it stands after
    void settle() {
        wavesSettled(p);
        card.refresh();
    }
};

void showsLibrary(WavesPage& w) {
    const Vc2WaveLibrary library = ownWavesOf(w.p).now().library;
    bool alike = true;
    for (int n = 1; n <= Vc2WaveLibrary::kNumbers; ++n) {
        const Vc2LibraryFile* f = library.at(n);
        const LibraryRow& row = w.view().list().rowOf(n);
        alike = alike && row.filled == (f != nullptr) && row.name == (f != nullptr ? f->name() : std::string());
    }
    w.check(alike, "the page's rows should be the session's waves");
    const juce::String title = LayoutCheck::allOf<juce::Label>(w.card).front()->getText();
    w.check(title.contains("58 of 127"), "the title should count the waves: " + title.toStdString());
    const juce::String type = Vc2Blocks::param(0, Blocks::Kind::osc, 0, "2e5");
    const juce::String wave = Vc2Blocks::param(0, Blocks::Kind::osc, 0, "2fe");
    withParams(w.p, { { type, (float)kPcm }, { wave, (float)kEmpty } }, [&] {
        w.card.refresh();
        w.check(w.view().list().rowOf(kEmpty).played, "a number an OSC of the patch is on should be marked");
    });
}

void previews(WavesPage& w) {
    const PluginVc2Preview& player = w.p.vc2Play().preview();
    w.at(1, kFar);
    w.check(w.lit("Preview") && w.about().find(" s.") != std::string::npos, "a wave's length should be said");
    w.press("Preview");
    w.check(player.playing() == 1, "Preview should play the wave chosen");
    w.press("Stop");
    w.check(player.playing() == 0, "and pressed again stop it");
    w.view().list().onHear(1);
    w.check(player.playing() == 1, "a double-click should play the wave chosen");
    w.press("Stop");
}

void litWhereTheyAct(WavesPage& w) {
    w.at(kEmpty, 1);
    for (const char* name : kTools) w.check(!w.lit(name), std::string(name) + " has no wave to take there");
    for (const char* name : kWaves) w.check(!w.lit(name), std::string(name) + " has no wave there");
    w.at(1, 1);
    for (const char* name : kTools) w.check(!w.lit(name), std::string(name) + " needs another number");
    w.press("Search Empty");
    w.check(w.view().to().getSelectedId() == kEmpty, "Search Empty should find 59");
    w.card.refresh();   // the box says so as its message comes, which a test's never does
    for (const char* name : kTools) w.check(w.lit(name), std::string(name) + " should be lit now");
}

void tools(WavesPage& w) {
    const std::string one = w.nameAt(1), two = w.nameAt(2), three = w.nameAt(3);
    w.at(1, kFar);
    w.press("Copy");
    w.check(w.asked.isEmpty(), "a copy to an empty number loses nothing, so it shouldn't ask");
    w.check(!w.lit("Delete") && !w.lit("Import...") && w.change().find("loading") != std::string::npos,
            "while rom.4 loads the page should say so, and nothing be asked of it");
    w.settle();
    w.check(w.nameAt(kFar) == one && w.view().list().chosen() == kFar, "the copy should be there, and chosen");
    w.at(kFar, 2);
    w.answer = false;
    w.press("Move");
    w.check(w.asked.contains(juce::String(two)), "a move over a wave should name it: " + w.asked.toStdString());
    w.settle();
    w.check(w.nameAt(2) == two, "and a no should leave it");
    w.answer = true;
    w.press("Move");
    w.settle();
    w.check(w.nameAt(2) == one && w.nameAt(kFar).empty(), "a yes should move it");
    w.at(2, 3);
    w.press("Exchange");
    w.settle();
    w.check(w.asked.isEmpty() && w.nameAt(2) == three && w.nameAt(3) == one, "Exchange should trade the two");
    w.press("Delete");
    w.settle();
    w.check(w.asked.contains(juce::String(one)) && w.nameAt(3).empty(), "Delete should ask, then empty the number");
}

void imports(WavesPage& w, const juce::File& work) {
    const juce::File wave = work.getChildFile("page tone.wav");
    juce::AudioBuffer<float> tone(2, 22050);
    for (int i = 0; i < tone.getNumSamples(); ++i)
        for (int side = 0; side < 2; ++side) tone.setSample(side, i, (float)(i % 100) / 200.0f);
    w.check(writeWav(wave, tone, 44100, 16), "the page's wave should be written");
    juce::File chosen = wave.withFileExtension("txt");
    w.card.chooseFile = [&chosen](const std::function<void(const juce::File&)>& reply) { reply(chosen); };
    w.at(1, 1);
    w.press("Import...");
    w.check(w.change().find(".wav") != std::string::npos, "a file rom.4 can't take should be said: " + w.change());
    chosen = wave;
    w.press("Import...");
    w.settle();
    // 3 emptied by the Delete before: the first empty number
    w.check(w.nameAt(3) == "page tone" && w.view().list().chosen() == 3, "the wave should come in at the first empty");
    const juce::String about(w.about());
    w.check(about.contains("Stereo, 0.50 s") && about.contains("from page tone.wav") && about.contains("Loop"),
            "its length, its file, and that it wants Loop or Vari, should be said: " + w.about());
    w.check(!w.view().list().rowOf(3).link && w.view().list().rowOf(1).link, "only the factory's are links");
}
} // namespace

void vc2WavesPageChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& work, const juce::File& pictures,
                        TestChecks& check) {
    ed.showPage(Blocks::kVc2WavesPage);
    auto* page = dynamic_cast<Vc2WavesPage*>(ed.pageView(Blocks::kVc2WavesPage));
    check(page != nullptr, "the VC-2 should have a WAVES page");
    if (page == nullptr) return;
    WavesPage w { page->card(), p, check };
    w.card.ask = [&w](const Vc2ProjectCard::Question& q, const std::function<void()>& yes) {
        w.asked = q.text;
        if (w.answer) yes();
    };
    w.settle();
    juce::ValueTree had("S");
    ownWavesOf(p).toState(had);
    showsLibrary(w);
    previews(w);
    litWhereTheyAct(w);
    tools(w);
    imports(w, work);
    if (pictures != juce::File()) check(writeSnapshot(ed, pictures.getChildFile("vc2-waves.png")), "no picture");
    ownWavesOf(p).fromState(had);
    wavesSettled(p);
    ed.showPage(Blocks::kVc2WavesPage);   // the editor's own refresh of the page that shows
    check(w.nameAt(3) != "page tone", "the page should follow a session given");
}
