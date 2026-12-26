#pragma once
// A project whose patches are of categories chosen here (v738), CategoryTest.cpp's and EditorCategoryTest.cpp's: the
// image's first patches, each given its own by rom.2's setter and writer.
#include "TestPatches.h"
#include "../Source/XtPatchCategory.h"
#include <array>

inline constexpr std::array<int, 6> kGiven { 3, 0, 3, 7, 3, 0 };   // 001's on
inline constexpr int kThree = 3, kThirdOfThree = 4;                // three of one, the last of them 005

inline juce::File writeCategoryProject(const juce::File& rom, const juce::File& project) {
    const std::vector<ImagePatch> image = imagePatches(rom);
    for (size_t k = 0; k < kGiven.size() && k < image.size(); ++k) {
        std::vector<uint8_t> store = image[k].store, bytes;
        if (!xtFwPatchRewrite(store, xtPatchCategorySets(kGiven[k]), bytes)) return {};
        const juce::String slot = juce::String((int)k + 1).paddedLeft('0', 3);
        writeTestFile(project.getChildFile("Patch").getChildFile(slot + " " + image[k].name + ".p00"), bytes);
    }
    return project;
}
