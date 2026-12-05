#pragma once
#include <juce_core/juce_core.h>
#include <functional>

// A test's run: the image its first argument names, and a folder of its own to work in
using TestRun = int (*)(const juce::File& rom, const juce::File& work);
// The same, given the arguments after the image (VSynthEmuEditorTest's snapshot folder, UI step 1)
using TestRunWith = std::function<int(const juce::File& rom, const juce::File& work, const juce::StringArray& rest)>;

// A test program's main: the usage if no image is named, else `run` under JUCE, in an app folder this run has to itself
// (TestAppDir.h), its work folder `name` in it.  Exits as the run does.
int testMain(int argc, char** argv, const char* name, TestRun run);
int testMain(int argc, char** argv, const char* name, const TestRunWith& run);

// This program again, `args` after its path, in this one's environment (its app folder too), for what only a fresh
// process shows: all it says, stdout and stderr, or "didn't start"
juce::String thisProgramSays(const juce::StringArray& args);

// A run that ends at its first failure (TEST_STOP_AT_FIRST, v660) goes past every destructor, TestAppDir's too: its app
// folder must go all the same (v662).  A fresh run of this program, made to fail so, and its folder looked for after
struct TestChecks;
void endsTidily(TestChecks& check, const juce::File& rom);
