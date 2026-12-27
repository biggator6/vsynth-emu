#pragma once
// What the editor asks the user (v725, out of the LIBRARY page's parts for its second user, the SAMPLING page's
// templates): a yes to a question, a folder, and a name typed over the one shown.
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>

namespace Ui {
// How a question is put, with its yes's word, and its answer given
using Ask = std::function<void(const juce::String& question, const juce::String& yes, std::function<void(bool yes)>)>;
// By an alert, the pages' own; their checks answer themselves
void askByAlert(const juce::String& question, const juce::String& yes, std::function<void(bool)> answer);

// A folder picked, asked as `title` and opened on `first`, `chooser` its owner's while it is open; none given where it is
// closed without one (v727, out of the SAMPLING page's two for the WAVE page's edits)
void pickFolder(std::unique_ptr<juce::FileChooser>& chooser, const juce::String& title, const juce::File& first,
                std::function<void(const juce::File&)> picked);

// A name's editor: Return gives what was typed, Escape or a click elsewhere leaves the name as it was
class Renamer final : public juce::TextEditor {
public:
    Renamer();
    std::function<void(const juce::String& name)> onName;
    void begin(juce::Rectangle<int> bounds, const juce::String& name);
};
} // namespace Ui
