#pragma once
#include <juce_core/juce_core.h>
#include "TestChecks.h"
#include "TestEnv.h"

// VSE_APP_DIR for the whole run: no test reads or writes the user's settings, or finds their image.  Named as the
// run's folder too (v662), so a run that ends at its first failure, past this destructor, takes it away all the same.
// A name of its own (v812): two runs begun at once had the one folder, and the first to end took it away.
struct TestAppDir {
    juce::File dir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                         .getNonexistentChildFile("vse-plugintest-" + juce::Uuid().toString(), "");
    TestAppDir() {
        const char* utf8 = dir.getFullPathName().toRawUTF8();
        setenv("VSE_APP_DIR", utf8, 1);
        testFolderToRemove() = std::filesystem::path(reinterpret_cast<const char8_t*>(utf8));
    }
    ~TestAppDir() {
        dir.deleteRecursively();
        testFolderToRemove().clear();
    }
};
