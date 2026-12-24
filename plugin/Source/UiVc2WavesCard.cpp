// The VC-2 mode's WAVES page: see UiVc2WavesCard.h (v811).  Checked by VSynthEmuEditorTest (EditorVc2WavesTest.cpp).
#include "UiVc2WavesCard.h"
#include "UiBlocks.h"
#include "UiControls.h"
#include "UiLook.h"
#include "UiVc2Kinds.h"
#include <optional>
#include <set>
#include <utility>

namespace {
using Line = Vc2WavesView::Line;
using State = Vc2WavesView::State;
constexpr int kPcm = 1, kLite = 0;   // [FW] OSC Type's value; a sample's type
constexpr const char *kTypeRow = "2e5", *kWaveRow = "2fe";   // [FW] OSC 1's Type and its PCM's Wave Number
constexpr double kXtRate = 44100.0;                          // [FW] the library's samples' rate
constexpr const char* kPatterns = "*.wav;*.aif;*.vpw";       // [FW] what rom.4's import takes (PluginVc2Waves)
constexpr int kButtonW = 84, kSearchW = 104;

// The Wave Numbers the patch's PCM OSCs are on, either zone's
std::set<int> numbersOnOscs(juce::AudioProcessorValueTreeState& s) {
    std::set<int> played;
    for (int zone = 0; zone < Vc2Blocks::kZones; ++zone)
        for (int osc = 0; osc < Blocks::kOscs; ++osc) {
            const auto value = [&](const char* row) {
                return Controls::paramValue(s, Vc2Blocks::param(zone, Blocks::Kind::osc, osc, row));
            };
            if (value(kTypeRow) == kPcm) played.insert(value(kWaveRow));
        }
    return played;
}

// A path's last name, either system's: the session may have come from the other
juce::String lastOf(const std::string& path) {
    return juce::String(path.substr(path.find_last_of("/\\") + 1));
}

juce::String titleOf(const PluginVc2Waves::Now& n) {
    if (!n.ready) return "WAVES (waits for rom.4 and its disk image)";
    const auto used = static_cast<int>(n.library.files().size());
    return "WAVES (" + juce::String(used) + " of " + juce::String(Vc2WaveLibrary::kNumbers) + ")";
}
} // namespace

const Vc2WavesCard::Tool Vc2WavesCard::kTools[] = {
    { "Copy", "The wave chosen, at the box's number too", &Vc2WaveLibrary::copy, true },
    { "Move", "The wave chosen to the box's number, its own left empty", &Vc2WaveLibrary::move, true },
    { "Exchange", "The wave chosen and the box's, each at the other's number", &Vc2WaveLibrary::exchange, false },
};

Vc2WavesCard::Vc2WavesCard(VSynthEmuProcessor& p) : Vc2KeptCard(p, "WAVES", "waves") {
    pressToRead();
    view_ = &setBody(std::make_unique<Vc2WavesView>(vc2SessionWaves(p_.vc2Play().ownWaves())));
    addButtons();
    chooseFile = [this](std::function<void(const juce::File&)> chosen) { launchChooser(std::move(chosen)); };
    view_->list().onChoose = [this](int) { refresh(); };
    view_->list().onHear = [this](int) {
        if (hear_->isEnabled()) preview();
    };
    view_->list().onDelete = [this](int) { remove(); };
    view_->to().onChange = [this] { refresh(); };
    refresh();
}

void Vc2WavesCard::addButtons() {
    const auto idle = [](const State& s) { return s.idle; };
    const auto there = [](const State& s) { return s.idle && s.filled; };
    const auto other = [](const State& s) { return s.idle && s.filled && s.to != s.chosen; };
    const auto heard = [](const State& s) { return s.heard; };
    hear_ = &view_->add({ Line::wave, "Preview", kButtonW, "The wave's sample at C4, at its own pitch; again to stop",
                          [this] { preview(); }, heard });
    view_->add({ Line::wave, "Import...", kButtonW, "A .wav, .aif or .vpw file in here, or at the first empty number",
                 [this] { import(); }, idle });
    view_->add({ Line::wave, "Delete", kButtonW, "This number emptied", [this] { remove(); }, there });
    const auto search = [this] {
        if (const auto empty = now_.library.firstEmpty()) view_->to().setSelectedId(*empty);
    };
    view_->add({ Line::tools, "Search Empty", kSearchW, "The box on the first empty number", search, idle });
    for (const Tool& tool : kTools)
        view_->add({ Line::tools, tool.name, kButtonW, tool.tip, [this, &tool] { use(tool); }, other });
}

void Vc2WavesCard::launchChooser(std::function<void(const juce::File&)> chosen) {
    chooser_ = std::make_unique<juce::FileChooser>("Import a wave", p_.lastPatchFolder(), kPatterns);
    const int flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    chooser_->launchAsync(flags, [reply = std::move(chosen)](const juce::FileChooser& fc) {
        if (fc.getResult() != juce::File()) reply(fc.getResult());
    });
}

void Vc2WavesCard::preview() {
    PluginVc2Preview& player = p_.vc2Play().preview();
    const int number = view_->list().chosen();
    const std::optional<Vc2WaveShown>& shown = view_->picture().shown(number);
    const bool stops = player.playing() == number;
    const bool plays = !stops && shown && player.play({ shown->frames, shown->channels, number });
    if (!plays) player.stop();
    refresh();
}

void Vc2WavesCard::changed(bool made, int then, const std::string& why) {
    refused_ = made ? juce::String() : "Not done: " + juce::String(why) + ".";
    if (made) view_->list().choose(then);
    refresh();
}

void Vc2WavesCard::change(const PluginVc2Waves::Change& change, int then) {
    std::string why;
    const bool made = p_.vc2Play().ownWaves().change(change, &why);
    changed(made, then, why);
}

void Vc2WavesCard::import() {
    const int chosen = view_->list().chosen();
    const std::optional<int> number = now_.library.at(chosen) != nullptr ? now_.library.firstEmpty() : chosen;
    if (!number) return changed(false, chosen, "every Wave Number is taken");
    chooseFile([this, number](const juce::File& file) {
        std::string why;
        const bool made = p_.vc2Play().ownWaves().importFile(file, number, &why);
        changed(made, *number, why);
    });
}

void Vc2WavesCard::use(const Tool& tool) {
    const int from = view_->list().chosen(), to = view_->to().getSelectedId();
    const auto go = [this, does = tool.does, from, to] {
        change([does, from, to](Vc2WaveLibrary& l) { return (l.*does)(from, to); }, to);
    };
    if (!tool.replaces || now_.library.at(to) == nullptr) return go();
    const juce::String mine(now_.library.fileName(from)), theirs(now_.library.fileName(to));
    ask({ juce::String(tool.name) + " over a wave", mine + " takes the place of " + theirs + ".  This can't be undone.",
          "Replace" },
        go);
}

void Vc2WavesCard::remove() {
    const int number = view_->list().chosen();
    if (now_.library.at(number) == nullptr || now_.loading) return;
    const juce::String goes(now_.library.fileName(number));
    ask({ "Delete a wave", goes + " goes from this session; no file of yours is touched.  This can't be undone.",
          "Delete" },
        [this, number] { change([number](Vc2WaveLibrary& l) { return l.remove(number); }, number); });
}

// What's known of the wave chosen, and why it can't be heard where it can't
juce::String Vc2WavesCard::aboutChosen() {
    const int number = view_->list().chosen();
    const Vc2LibraryFile* file = now_.library.at(number);
    if (file == nullptr) return now_.ready ? "Empty.  Import puts a wave here." : "";
    juce::StringArray said;
    const std::optional<Vc2WaveShown>& shown = view_->picture().shown(number);
    if (shown && !shown->frames.empty()) {
        const double seconds = static_cast<double>(shown->frames.size() / (size_t)shown->channels) / kXtRate;
        said.add(juce::String(shown->channels == 2 ? "Stereo, " : "Mono, ") + juce::String(seconds, 2) + " s.");
    }
    if (now_.library.own(number)) {
        said.add("Yours" + (file->from.empty() ? juce::String() : ", from " + lastOf(file->from)) + ".");
        if (shown && shown->type == kLite)   // [FW] its loop's switch on (HARDWARE_FIRMWARE.md {#vc2-session-waves})
            said.add("A PCM OSC plays it with its Loop or its Vari on: with both off the XT leaves it silent.");
    }
    if (view_->list().rowOf(number).played) said.add("An OSC of the patch is on it.");
    return said.joinIntoString("\n");
}

void Vc2WavesCard::refresh() {
    PluginVc2Play& play = p_.vc2Play();
    now_ = play.ownWaves().now();
    setHeading(titleOf(now_));
    view_->show(now_.library, numbersOnOscs(p_.apvts));
    const int chosen = view_->list().chosen();
    const std::optional<Vc2WaveShown>& shown = view_->picture().shown(chosen);
    const bool heard = shown && !shown->frames.empty() && play.player() != nullptr;
    const bool filled = now_.library.at(chosen) != nullptr;
    view_->light({ now_.ready && !now_.loading, filled, heard, chosen, view_->to().getSelectedId() });
    const bool playing = play.preview().playing() == chosen;
    hear_->setButtonText(playing ? "Stop" : "Preview");
    hear_->setToggleState(playing, juce::dontSendNotification);
    const juce::String made = refused_.isNotEmpty() ? refused_ : now_.said;
    view_->say(aboutChosen(), now_.loading ? juce::String("rom.4 is loading the waves...") : made);
    view_->draw(now_.seq);
}

Vc2WavesPage::Vc2WavesPage(VSynthEmuProcessor& p) : card_(p) { addAndMakeVisible(card_); }

void Vc2WavesPage::resized() { card_.setBounds(getLocalBounds().reduced(Look::inset)); }
