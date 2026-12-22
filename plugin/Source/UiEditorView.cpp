// The editor's View menu and what it chooses (UiEditor.h; v719): the window's size, and the skin (v720)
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
        .showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&pageBar_->viewButton()), [editor](int item) {
            if (editor != nullptr) editor->chooseView(item);
        });
}

void SynthEditor::chooseView(int item) {
    if (const auto s = ViewMenu::sizeAsked(item)) setScale(*s);
    if (const Skins::Skin* skin = ViewMenu::skinAsked(item)) {
        Skins::wear(*skin);
        Skins::keep(*skin);
        wearSkin();
    }
}

// The drawing made again in the skin worn, at the page, the block, the lower panel's view and the size it was: a
// control given its colours as it was made has no other way to take new ones.  The other editors follow on their timers
void SynthEditor::wearSkin() {
    const auto lowerPanel = [this]() -> LowerPanel& {
        return vc2() ? vc2Synth_->lower() : *lower_;
    };
    const int shownPage = page(), block = selected();
    const auto view = lowerPanel().view();
    const bool keyboard = keyboardShown();
    makeDrawing();
    showKeyboard(keyboard);
    select(block);
    lowerPanel().showView(view);
    showPage(shownPage);
    if (!vc2()) showZone();
    repaint();
}
