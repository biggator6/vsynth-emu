#pragma once
// A VC-2 project browsed for a check (v809; the MIC SETTING and CHORD MEMORY cards' "Read project's"): made in the test's
// own folder with one empty patch, that patch the browsed one until this goes, when the one before is again.
#include "TestChecks.h"
#include "../Source/PluginProcessor.h"
#include "../Source/PluginProject.h"

class TestBrowsed final {
public:
    TestBrowsed(VSynthEmuProcessor& p, const juce::File& project, TestChecks& check)
        : p_(p), key_(modePatches(PluginMode::vc2).browsedKey), was_(p.apvts.state[key_]) {
        const juce::File patch = project.getChildFile("Patch").getChildFile("001.p02");
        check(patch.create().wasOk(), "the card's project should be made");
        p_.apvts.state.setProperty(key_, patch.getFullPathName(), nullptr);
    }
    ~TestBrowsed() { p_.apvts.state.setProperty(key_, was_, nullptr); }
    TestBrowsed(const TestBrowsed&) = delete;
    TestBrowsed& operator=(const TestBrowsed&) = delete;

private:
    VSynthEmuProcessor& p_;
    const juce::Identifier key_;
    const juce::var was_;
};
