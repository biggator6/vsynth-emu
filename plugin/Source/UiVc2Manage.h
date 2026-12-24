#pragma once
// The VC-2's rows of the patch box's Save... menu past its saves (v804; research/UI_DESIGN.md, "The patch box"): Compare
// with a patch of the project, back to the edit, Copy Controller Settings... and Delete (PluginVc2Manage.h).  The two
// that change files ask first.
#include "PluginVc2Manage.h"
#include "UiPatchSave.h"

class VSynthEmuProcessor;

// What the rows act on; `done` after a row changed what plays or a file.  Each row, and each window it opens, does
// nothing once `owner` is gone, whose own `processor` and `compare` are
struct Vc2Managed {
    VSynthEmuProcessor& processor;
    Vc2Compare& compare;
    juce::Component::SafePointer<juce::Component> owner;
    juce::File patch;                  // the patch browsed, none for one not from a file
    juce::Array<juce::File> patches;   // its project's
    std::function<void()> done;
};
std::vector<SaveChoice> vc2ManageRows(const Vc2Managed& m);

// The copy's range, as its window's FROM and TO give it, either way round (a test's way in)
juce::Array<juce::File> vc2CopyRange(const juce::Array<juce::File>& patches, int from, int to);
