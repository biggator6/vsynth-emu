// A patch's Category: see XtPatchCategory.h (v738).
#include "XtPatchCategory.h"
#include "XtFiles.h"
#include "XtFirmware.h"
#include "XtFwMachine.h"
#include <algorithm>
#include <array>

namespace {
// [FW] the PATCH Category window's buttons, a record each, its text's address first: No Assign's (0x89839ea0 in the
// image, .data's source), the other fifteen after it in the categories' order
constexpr uint32_t kButtons = 0x89839ea0, kButtonBytes = 40;
constexpr int kLongestName = 32;
// [MAN p. 62] a button's two lines are two sounds ("Pad/Strings"), but of these a phrase ("Melodic Sequence")
constexpr std::array<int, 2> kPhrases { 9, 10 };
} // namespace

int xtPatchCategory(const std::vector<uint8_t>& store) { return xtPatchValue(store, kXtPatchCategoryId); }

int xtPatchCategoryOfFile(const uint8_t* file, size_t size) {
    const std::vector<uint8_t> bytes = xtPatchFileBytes(file, size);
    return bytes.empty() ? 0 : xtPatchCategory(bytes);
}

std::vector<std::string> xtPatchCategoryNames() {
    if (xtFwRomPath().empty()) return {};
    xtfw::Machine m(xtFwRomPath());
    if (!m.ok) return {};
    std::vector<std::string> names;
    for (int category = 0; category < kXtPatchCategories; ++category) {
        const uint32_t text = m.cpu.rd32(kButtons + kButtonBytes * static_cast<uint32_t>(category));
        std::array<char, kLongestName> read {};
        m.cpu.read(text, reinterpret_cast<uint8_t*>(read.data()), read.size() - 1);
        std::string name(read.data());
        const bool phrase = std::ranges::find(kPhrases, category) != kPhrases.end();
        std::ranges::replace(name, '\n', phrase ? ' ' : '/');
        names.push_back(std::move(name));
    }
    return names;
}
