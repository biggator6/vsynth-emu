#pragma once
#include <juce_core/juce_core.h>
#include "TestChecks.h"
#include "TestEnv.h"

// VSE_APP_DIR for the whole run: no test reads or writes the user's settings, or finds their image.  Named as the
// run's folder too (v662), so a run that ends at its first failure, past this destructor, takes it away all the same.
// Its name its own by a random ID (v733): two runs started together both found one name free, and the first to end took
// the other's folder away.
struct TestAppDir {
    juce::File dir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                         .getChildFile("vse-plugintest-" + juce::Uuid().toString());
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
