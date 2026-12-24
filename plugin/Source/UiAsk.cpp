// What the editor asks the user (UiAsk.h, v725)
#include "UiAsk.h"
#include "UiLook.h"

namespace Ui {
void askByAlert(const juce::String& question, const juce::String& yes, std::function<void(bool)> answer) {
    const auto options = juce::MessageBoxOptions::makeOptionsOkCancel(juce::MessageBoxIconType::QuestionIcon, yes,
                                                                      question, yes, "Cancel");
    juce::AlertWindow::showAsync(options, [reply = std::move(answer)](int result) { reply(result == 1); });
}

Renamer::Renamer() {
    setFont(Look::sans(11.0f));
    setColour(backgroundColourId, Look::field);
    setColour(textColourId, Look::text);
    setColour(focusedOutlineColourId, Look::accent);
    onReturnKey = [this] {
        const juce::String name = getText();
        setVisible(false);
        if (onName) onName(name);
    };
    onEscapeKey = [this] { setVisible(false); };
    onFocusLost = [this] { setVisible(false); };
}

void Renamer::begin(juce::Rectangle<int> bounds, const juce::String& name) {
    setBounds(bounds);
    setText(name, juce::dontSendNotification);
    setVisible(true);
    if (isShowing()) grabKeyboardFocus();
    selectAll();
}
} // namespace Ui
