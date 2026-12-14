// A project cleaned as Clean Project cleans it: see XtProjectClean.h (v606).
#include "XtProjectClean.h"
#include "XtFiles.h"
#include "XtFirmware.h"

using xtfile::fail;

namespace {
// [FW] A store's first byte is the work area's state of its number (0x894808e0): 2 an empty number, 3 one the
// renumbering moved a patch from (0x894800d0); a number of state 0 or 1 holds a patch the save writes (0x8948ff90)
constexpr uint8_t kEmptyState = 2, kVacatedState = 3;

size_t at(int number) { return static_cast<size_t>(number); }

bool holdsPatch(const std::vector<uint8_t>& store) {
    return store.front() != kEmptyState && store.front() != kVacatedState;
}

// Where each number's patch came from after the renumbering's copies, in their order: a copy takes its source's
// origin and leaves the source none
std::vector<int> originsOf(const std::vector<XtCleanMove>& copied) {
    std::vector<int> origin(at(kXtProjectPatches) + 1);
    for (size_t n = 0; n < origin.size(); ++n) origin[n] = static_cast<int>(n);
    for (const XtCleanMove& c : copied) {
        if (c.to < 1 || c.to > kXtProjectPatches || c.from < 1 || c.from > kXtProjectPatches) continue;
        origin[at(c.to)] = origin[at(c.from)];
        origin[at(c.from)] = 0;
    }
    return origin;
}
} // namespace

std::vector<XtCleanHeld> xtCleanHeld(const XtProject& project) {
    std::vector<XtCleanHeld> held(at(kXtProjectWaves) + 1, XtCleanHeld::none);
    for (int n = 1; n <= kXtProjectWaves; ++n)
        if (const XtProjectWave* w = xtProjectWaveAt(project, n))
            held[at(n)] = w->kind == XtWaveKind::link ? XtCleanHeld::link : XtCleanHeld::user;
    return held;
}

std::optional<std::vector<std::vector<uint8_t>>> xtCleanBank(const XtProjectSource& source, const XtProject& project,
                                                             std::string* why) {
    static const uint8_t kNone = 0;
    std::vector<uint8_t> empty;
    if (!xtFwPatchStore(&kNone, 0, empty)) {
        fail(why, "the firmware's default patch failed");
        return std::nullopt;
    }
    empty.front() = kEmptyState;
    std::vector<std::vector<uint8_t>> bank;
    for (int n = 1; n <= kXtProjectPatches; ++n) {
        if (!xtProjectPatchAt(project, n)) {
            bank.push_back(empty);
            continue;
        }
        auto store = xtProjectStoreAt(source, project, n, why);
        if (!store) return std::nullopt;
        bank.push_back(std::move(*store));
    }
    return bank;
}

XtCleanPlan xtCleanPlanOf(const XtProject& project, const XtFwCleaned& cleaned) {
    XtCleanPlan plan;
    for (int n = 1; n <= kXtProjectWaves; ++n) {
        const XtProjectWave* file = xtProjectWaveAt(project, n);
        if (const int to = cleaned.number[at(n)]; to > 0) plan.waves.push_back({ n, to, file ? file->file : "" });
    }
    plan.deleted = cleaned.deleted;
    const std::vector<int> origin = originsOf(cleaned.copied);
    for (int n = 1; n <= kXtProjectPatches; ++n) {
        const std::vector<uint8_t>& store = cleaned.stores[at(n - 1)];
        const XtProjectPatch* from = xtProjectPatchAt(project, origin[at(n)]);
        if (holdsPatch(store)) plan.patches.push_back({ origin[at(n)], n, from ? from->file : "", store });
    }
    return plan;
}

std::optional<XtCleanPlan> xtProjectClean(const XtProjectSource& source, const XtProject& project,
                                          const XtCleanOptions& options, std::string* why) {
    const auto bank = xtCleanBank(source, project, why);
    if (!bank) return std::nullopt;
    const auto cleaned = xtFwClean(*bank, xtCleanHeld(project), options, why);
    if (!cleaned) return std::nullopt;
    return xtCleanPlanOf(project, *cleaned);
}
