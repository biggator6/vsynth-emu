// xt_vc2patch's part for the Patch Controller Copy (v804; Vc2ControllerCopy.h): from a source of each Patch Category, its
// controls drawn, to every patch of the disk image's Internal.vc2, rom.4's Execute's stores against the rule read from
// it: each control's Source, Sens 1 and Sens 2 the source's, by vc2StorePut (held to rom.4's setters by the parts
// before), the controls by the category, and no other byte moved.  XT_VC2PATCH_MAIN only.
#ifdef XT_VC2PATCH_MAIN
#include "Vc2ControllerCopy.h"
#include "Vc2Params.h"
#include "Vc2PatchCheck.h"
#include "Vc2PatchFile.h"
#include "Vc2PatchStore.h"
#include <array>
#include <random>

namespace {
constexpr int kCategory = 0x12c, kControls = 0x16a, kStride = 5, kControlCount = 8;   // [FW]
constexpr std::array<int, 3> kCopied { 0, 2, 4 };   // [FW] Source, Sens 1 and Sens 2 of each five
// [FW] the controls that go, a bit each, by the source's category (0x8944fbfc's table)
constexpr unsigned kFirstFour = 0x0f, kAll = 0xff, kSecondAndFourth = 0x0a;
constexpr std::array<unsigned, 12> kGoing { kFirstFour, kFirstFour, kFirstFour, kFirstFour, kFirstFour, kFirstFour,
                                            kFirstFour, kAll, kAll, kAll, kSecondAndFourth, kSecondAndFourth };

using Store = std::vector<uint8_t>;

// `store` made a source of `category`: every ID of its controls drawn over the ID's range
void drawCopySource(Store& store, int category, std::mt19937& rng) {
    vc2StorePut(store, kCategory, category);
    for (int id = kControls; id < kControls + kStride * kControlCount; ++id) {
        const XtParamDesc& d = *vc2ParamDesc(id);
        vc2StorePut(store, id, d.min + (int)(rng() % (unsigned)(d.max - d.min + 1)));
    }
}

Store copiedByRule(const Store& source, Store into, unsigned going) {
    for (int k = 0; k < kControlCount; ++k)
        for (const int part : kCopied) {
            const int id = kControls + kStride * k + part;
            if (going >> k & 1u) vc2StorePut(into, id, xtStoreValue(vc2Store(), source, id));
        }
    return into;
}
} // namespace

long vc2PatchControllerCopies(const std::vector<Vc2PatchOnDisk>& files, int seed) {
    Vc2PatchTally t { "controller copy" };
    std::mt19937 rng((unsigned)seed);
    std::vector<Store> patches;
    for (const Vc2PatchOnDisk& f : files) {
        Vc2PatchFile read;
        if (vc2PatchRead(f.bytes.data(), f.bytes.size(), read)) patches.push_back(read.store);
        else t.differs(f.name + " didn't read");
    }
    for (size_t category = 0; category < kGoing.size() && !patches.empty(); ++category) {
        Store source = patches[rng() % patches.size()];
        drawCopySource(source, (int)category, rng);
        std::vector<Store> into = patches;
        std::string why;
        if (!vc2ControllerCopy(source, into, &why)) t.differs("category " + std::to_string(category) + ": " + why);
        for (size_t k = 0; k < into.size(); ++k, ++t.compared)
            if (into[k] != copiedByRule(source, patches[k], kGoing[category]))
                t.differs("category " + std::to_string(category) + " to patch " + std::to_string(k + 1));
    }
    return t.say("patches copied to, the whole store each, over " + std::to_string(kGoing.size()) + " categories");
}
#endif
