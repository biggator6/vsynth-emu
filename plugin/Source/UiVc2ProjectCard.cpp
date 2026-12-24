// A card of a project's system file: see UiVc2ProjectCard.h (v809).  Checked by VSynthEmuEditorTest (EditorVc2MicCardTest.cpp,
// EditorVc2ChordTest.cpp).
#include "UiVc2ProjectCard.h"
#include "PluginProject.h"
#include "XtFiles.h"
#include <utility>

namespace {
constexpr int kReadW = 104, kRun = 1;   // the window's own answer for its first button
} // namespace

Vc2ProjectCard::Vc2ProjectCard(VSynthEmuProcessor& p, const juce::String& title, const juce::String& what)
    : Card(title), p_(p), what_(what) {
    ask = [this](const Question& q, const std::function<void()>& then) {
        const auto options = juce::MessageBoxOptions::makeOptionsOkCancel(juce::MessageBoxIconType::QuestionIcon,
                                                                          q.title, q.text, q.yes, "Cancel");
        const juce::Component::SafePointer<Vc2ProjectCard> card(this);
        juce::AlertWindow::showAsync(options, [card, then](int result) {
            if (result == kRun && card != nullptr) then();
        });
    };
}

juce::TextButton& Vc2ProjectCard::press(Press b) {
    juce::TextButton& button = toTitle(std::make_unique<juce::TextButton>(b.name), b.width);
    button.setTooltip(b.tip);
    button.onClick = std::move(b.does);
    return button;
}

juce::TextButton& Vc2ProjectCard::pressToRead() {
    juce::TextButton& button = press({ "Read project's", kReadW, "", [this] { askRead(); } });
    button.setTooltip("The browsed project's " + what_ + " in for these");
    return button;
}

bool Vc2ProjectCard::readProject(std::string* why) {
    const ModePatches& kind = modePatches(PluginMode::vc2);
    const juce::String browsed = p_.apvts.state[kind.browsedKey].toString();
    if (browsed.isEmpty()) return xtfile::fail(why, "No project's patch is browsed.");
    const bool read = readFrom(projectOf(juce::File(browsed), kind.extension).project, why);
    refresh();
    return read;
}

void Vc2ProjectCard::readOrSay() {
    std::string why;
    if (readProject(&why)) return;
    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Not read", juce::String(why));
}

void Vc2ProjectCard::askRead() {
    if (!own()) return readOrSay();
    ask({ "Read the project's " + what_,
          "The browsed project's " + what_ + " take the place of this session's.  This can't be undone.", "Read" },
        [this] { readOrSay(); });
}
