#include "TestMain.h"
#include "TestAppDir.h"
#include "TestChecks.h"
#include <juce_events/juce_events.h>
#include <cstdio>

namespace {
const juce::String kEndsAtFirst = "--ends-at-first";
const char* const kFailedOnPurpose = "the run's one check, failed on purpose";

// endsTidily's fresh run: its app folder made and said, then its one check failed, which under TEST_STOP_AT_FIRST
// ends the program there
int endsAtFirst() {
    const TestAppDir appDir;
    appDir.dir.createDirectory();
    std::printf("%s\n", appDir.dir.getFullPathName().toRawUTF8());
    std::fflush(stdout);
    TestChecks check { "ends-at-first" };
    check(false, kFailedOnPurpose);
    return 0;   // only without TEST_STOP_AT_FIRST
}
} // namespace

int testMain(int argc, char** argv, const char* name, const TestRunWith& run) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s rom.2.bin\n", argc > 0 ? argv[0] : "");
        return 1;
    }
    juce::ScopedJuceInitialiser_GUI init;
    if (argc == 3 && kEndsAtFirst == argv[2]) return endsAtFirst();
    TestAppDir appDir;
    const juce::File work = appDir.dir.getChildFile(name);
    work.createDirectory();
    juce::StringArray rest;
    for (int i = 2; i < argc; ++i) rest.add(argv[i]);
    return run(juce::File::getCurrentWorkingDirectory().getChildFile(argv[1]), work, rest);
}

juce::String thisProgramSays(const juce::StringArray& args) {
    juce::ChildProcess child;
    juce::StringArray all { juce::File::getSpecialLocation(juce::File::currentExecutableFile).getFullPathName() };
    all.addArray(args);
    if (!child.start(all, juce::ChildProcess::wantStdOut | juce::ChildProcess::wantStdErr)) return "didn't start";
    const juce::String said = child.readAllProcessOutput();
    child.waitForProcessToFinish(120000);
    return said;
}

void endsTidily(TestChecks& check, const juce::File& rom) {
    const bool was = std::getenv("TEST_STOP_AT_FIRST") != nullptr;
    setenv("TEST_STOP_AT_FIRST", "1", 1);
    const juce::String said = thisProgramSays({ rom.getFullPathName(), kEndsAtFirst });
    if (!was) unsetenv("TEST_STOP_AT_FIRST");
    const juce::File folder(said.upToFirstOccurrenceOf("\n", false, false).trim());
    const std::string where = folder.getFullPathName().toStdString();
    check(said.contains(kFailedOnPurpose), "a run made to fail should fail: \"" + said.trim().toStdString() + "\"");
    check(folder.getFileName().startsWith("vse-plugintest") && !folder.exists(),
          "a run ended at its first failure should leave no app folder (v662): " + where);
}

int testMain(int argc, char** argv, const char* name, TestRun run) {
    return testMain(argc, argv, name, [run](const juce::File& rom, const juce::File& work, const juce::StringArray&) {
        return run(rom, work);
    });
}
