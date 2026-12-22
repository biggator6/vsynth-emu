// The editor's View menu and what it chooses (UiEditor.h; v719): the window's size
#include "UiEditor.h"
#include "UiViewMenu.h"
#include "UiWindowSize.h"

void SynthEditor::setScale(float s) {
    setSize(juce::roundToInt(Look::width * s), juce::roundToInt((float)drawing_.getHeight() * s));
}

// The View menu under its button, what is chosen done if the editor is still there
void SynthEditor::showViewMenu() {
    const float largest = WindowSize::fitting(Look::maxScale, WindowSize::screenHere(), drawing_.getHeight());
    const juce::Component::SafePointer<SynthEditor> editor(this);
    ViewMenu::viewItems(scale(), largest)
        .showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&pageBar_.viewButton()), [editor](int item) {
            if (editor != nullptr) editor->chooseView(item);
        });
}

void SynthEditor::chooseView(int item) {
    if (const auto s = ViewMenu::sizeAsked(item)) setScale(*s);
}
