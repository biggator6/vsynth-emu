#pragma once
// The sampler's eight templates as the plugin keeps them (v725; HARDWARE_FIRMWARE.md {#sampler-templates}): the XT's,
// whole, and the one chosen, each in settings.xml for every project and format; what is set is set in the one chosen,
// as on the XT.  Until the firmware has been read (its factory eight, or a project's file put in) they are stand-ins,
// kept nowhere.  The message thread's.
#include "XtFwTemplates.h"
#include <juce_core/juce_core.h>
#include <cstddef>
#include <optional>

class SamplingTemplates {
public:
    explicit SamplingTemplates(const XtTemplate& standIn);   // settings.xml's, or stand-ins
    bool made() const { return made_; }
    const XtTemplates& all() const { return all_; }
    void put(const XtTemplates& templates);                  // all eight, kept
    size_t chosen() const { return chosen_; }
    void choose(size_t t);
    int at(int id) const { return all_[chosen_].at(id); }    // the chosen one's
    void set(int id, int value);
    void rename(const juce::String& name);                   // what of it the XT can show, eight characters

    static constexpr size_t kFirst = 3;                      // [d-48] Resampl: a synth has seldom an input
private:
    void keep(size_t t) const;
    XtTemplates all_;
    size_t chosen_ = kFirst;
    bool made_ = false;
};

// A project's file of them, in the folder `project`: read; and written, over any there.  None or false, and why, if it
// can't be, which for a write is also a folder that is no project's, and the factory's, which is read only
std::optional<XtTemplates> templatesOf(const juce::File& project, juce::String& why);
bool templatesInto(const juce::File& project, const XtTemplates& templates, juce::String& why);
