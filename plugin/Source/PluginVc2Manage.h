#pragma once
// The VC-2's patches managed (v804; HARDWARE_FIRMWARE.md {#vc2-patch-manage}; the manual's pp. 22-23): PATCH Write's
// Compare, PATCH Delete and the Patch Controller Copy, on a project's .p02 files.  Neither of the last two touches the
// plugin's own factory project, as the XT's presets can't be deleted.  Message thread.
#include <juce_core/juce_core.h>
#include <cstdint>
#include <string>
#include <vector>

class VSynthEmuProcessor;

// Compare: another patch played as its file has it, the edit kept aside until it's called back
class Vc2Compare {
public:
    bool on() const { return with_ != juce::File(); }
    const juce::File& with() const { return with_; }
    juce::String editName() const { return name_; }   // the edit's patch's name, while it's on
    // Whether the patch compared is still what plays: a host's program or session may have put another over it
    bool plays(const VSynthEmuProcessor& p) const;
    // `patch` played.  The edit is kept the first time, so patch after patch can be heard; false for a file that won't
    // load, and what played before it goes on
    bool begin(VSynthEmuProcessor& p, const juce::File& patch);
    void end(VSynthEmuProcessor& p);   // the edit back, every move of it; nothing when it isn't on
    void forget();                     // another patch was loaded: the edit let go, as a load does without Compare

private:
    std::vector<uint8_t> edit_;
    std::string name_, heard_;   // the edit's name, and the patch compared's
    juce::File with_;
};

// Whether `patch` is one of the plugin's own factory project's, which aren't deleted or copied to
bool vc2FactoryPatch(const juce::File& patch);

// `patch` to the Trash; false (and why) for a factory patch, or a file that won't go
bool deleteVc2Patch(const juce::File& patch, std::string* why = nullptr);

// The controller settings of the patch playing, as it's edited now, into each file of `into` by rom.4's own copy
// (Vc2ControllerCopy.h).  Every file is read and made before one is written; false (and why) with none written for a
// factory patch or a file that won't read, and, naming it, for one that won't write
bool copyVc2Controllers(VSynthEmuProcessor& p, const juce::Array<juce::File>& into, std::string* why = nullptr);
