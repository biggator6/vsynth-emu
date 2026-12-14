// xt_files' cleans (v606, XT_FILES_MAIN; its main is XtFilesCheck.cpp's): a project cleaned by rom.2's Clean Project
// (XtProjectClean.h), each of the four settings of its two options, held to the rule read independently
// (HARDWARE_FIRMWARE.md {#clean-project}):
//   - the waves kept are those the store holds that a patch plays (the model's references, xtPatchWaveRefs, of every
//     store in the bank), with "Keep unused user waves" every user wave too, numbered 1, 2, 3 … in order;
//   - the rest of what the store holds deleted, in order, and what it holds after its moves the kept waves at their
//     new numbers, each as it was (a user wave or a link);
//   - the patches at 1 … 492 closed up from 1 in order without "Keep patch numbering", the rest where they were; each
//     one's state 1 where it moved, else as it was; its OSCs' waves as the rewrite gives them and every other byte as
//     its source's; each number it moved from left as the renumbering leaves it (state 3), the others empty (2).
#ifdef XT_FILES_MAIN
#include "XtProjectCheck.h"
#include "XtProjectClean.h"
#include "XtFiles.h"
#include <algorithm>
#include <cstdio>
#include <set>

namespace {
using xtfile::fnv;

// [FW] Rhythm mode's patches (0x897a0f80: 493, and 508 + 4), which the renumbering never moves; the states of a number
// (0x894808e0): 1 a patch the renumbering moved there, 2 empty, 3 one it moved a patch from
constexpr int kRhythmFirst = 493;
constexpr uint8_t kMovedState = 1, kEmptyState = 2, kVacatedState = 3;

size_t at(int number) { return static_cast<size_t>(number); }

// What one clean's line counts
struct CleanTally {
    int keptUnused = 0, heldDeleted = 0, numbersWrong = 0, deletesWrong = 0, heldWrong = 0, patchesWrong = 0;
    int wavesWrong = 0;
    int statesWrong = 0, emptyPlaying = 0, loadWrong = 0;
    long bytesMoved = 0;
    uint64_t hash = 0xcbf29ce484222325ull;
};

// The four settings, each with its line's words
struct CleanSetting {
    const char* name;
    XtCleanOptions options;
};
constexpr CleanSetting kSettings[] = {
    { "keeping neither", { false, false } },
    { "keeping unused user waves", { true, false } },
    { "keeping patch numbering", { false, true } },
    { "keeping both", { true, true } },
};

// The waves the rule keeps, by number, in order
std::vector<int> keptByRule(const std::vector<std::vector<uint8_t>>& bank, const std::vector<XtCleanHeld>& held,
                            const XtCleanOptions& options) {
    std::set<int> kept;
    for (const std::vector<uint8_t>& store : bank)
        for (const XtWaveRef& r : xtPatchWaveRefs(store))
            if (at(r.wave) < held.size() && held[at(r.wave)] != XtCleanHeld::none) kept.insert(r.wave);
    for (size_t n = 1; options.keepUnusedWaves && n < held.size(); ++n)
        if (held[n] == XtCleanHeld::user) kept.insert(static_cast<int>(n));
    return { kept.begin(), kept.end() };
}

// The waves: the table, the deletes and what the store holds after, against the rule
void tallyWaves(const std::vector<int>& kept, const std::vector<XtCleanHeld>& held, const XtFwCleaned& cleaned,
                CleanTally& t) {
    std::vector<int> number(held.size(), 0), deleted;
    std::vector<XtCleanHeld> after(held.size(), XtCleanHeld::none);
    for (size_t k = 0; k < kept.size(); ++k) {
        number[at(kept[k])] = static_cast<int>(k) + 1;
        after[k + 1] = held[at(kept[k])];
    }
    for (size_t n = 1; n < held.size(); ++n)   // 0x89481640 deletes each number left unmarked, held or not
        if (number[n] == 0) {
            deleted.push_back(static_cast<int>(n));
            t.heldDeleted += held[n] != XtCleanHeld::none;
        }
    for (size_t n = 0; n < held.size(); ++n) t.numbersWrong += cleaned.number[n] != number[n];
    std::vector<int> apart;
    std::ranges::set_symmetric_difference(deleted, std::set<int>(cleaned.deleted.begin(), cleaned.deleted.end()),
                                          std::back_inserter(apart));
    t.deletesWrong = static_cast<int>(apart.size()) + (apart.empty() && deleted != cleaned.deleted);
    for (size_t n = 0; n < held.size(); ++n) t.heldWrong += cleaned.held[n] != after[n];
}

// Where the rule puts each number's patch, the numbers with a patch file read from the project itself: 1 … 492 closed
// up from 1 in order unless the numbering is kept
std::vector<int> newNumbersByRule(const XtProject& project, const XtCleanOptions& options) {
    std::vector<int> to(at(kXtProjectPatches) + 1, 0);
    int next = 1;
    for (int n = 1; n <= kXtProjectPatches; ++n)
        if (xtProjectPatchAt(project, n)) to[at(n)] = options.keepPatchNumbering || n >= kRhythmFirst ? n : next++;
    return to;
}

// The patches: where each went, its state, its waves and every other byte, against the rule; the numbers left
void tallyPatches(const XtProject& project, const std::vector<std::vector<uint8_t>>& bank,
                  const XtCleanOptions& options, const XtFwCleaned& cleaned, const XtCleanPlan& plan, CleanTally& t) {
    const std::vector<int> to = newNumbersByRule(project, options);
    std::set<int> held;
    for (const XtCleanPatch& p : plan.patches) {
        held.insert(p.to);
        t.patchesWrong += p.from < 1 || to[at(p.from)] != p.to;
        if (p.from < 1) continue;
        const std::vector<uint8_t>& was = bank[at(p.from - 1)];
        std::vector<uint8_t> now = p.store;
        t.statesWrong += now.front() != (p.from == p.to ? was.front() : kMovedState);
        now.front() = was.front();
        xtCheckRenumbered(was, now, cleaned.number, t.wavesWrong, t.bytesMoved);
        t.hash = fnv(p.store.data(), p.store.size(), fnv(&p.to, sizeof p.to, t.hash));
    }
    for (int n = 1; n <= static_cast<int>(bank.size()); ++n) {
        if (held.contains(n)) continue;
        const bool moved = std::ranges::any_of(cleaned.copied, [n](const XtCleanMove& c) { return c.from == n; });
        t.statesWrong += cleaned.stores[at(n - 1)].front() != (moved ? kVacatedState : kEmptyState);
    }
    t.patchesWrong += std::ranges::count_if(to, [](int n) { return n > 0; }) != std::ssize(plan.patches);
}

// One project's clean with one setting, and its line; how many came out wrong
int checkClean(const std::string& name, const XtProjectSource& source, const XtProject& project,
               const CleanSetting& setting) {
    std::string why;
    const auto bank = xtCleanBank(source, project, &why);
    const std::vector<XtCleanHeld> held = xtCleanHeld(project);
    const auto cleaned = bank ? xtFwClean(*bank, held, setting.options, &why) : std::nullopt;
    if (!cleaned) {
        std::printf("clean %s, %s: %s\n", name.c_str(), setting.name, why.c_str());
        return 1;
    }
    const XtCleanPlan plan = xtCleanPlanOf(project, *cleaned);
    CleanTally t;
    const std::vector<int> kept = keptByRule(*bank, held, setting.options);
    tallyWaves(kept, held, *cleaned, t);
    tallyPatches(project, *bank, setting.options, *cleaned, plan, t);
    for (const std::vector<uint8_t>& store : *bank)
        t.emptyPlaying += store.front() == kEmptyState && !xtPatchWaveRefs(store).empty();
    for (const XtProjectWave& w : project.waves)   // the store as the load leaves it, each number's first file
        t.loadWrong += xtProjectWaveAt(project, w.slot) == &w
                       && (held[at(w.slot)] == XtCleanHeld::none
                           || (held[at(w.slot)] == XtCleanHeld::link) != (w.kind == XtWaveKind::link));
    for (const XtCleanWave& w : plan.waves) {
        t.keptUnused += xtProjectPlayers(project, w.from).empty();
        t.hash = fnv(&w.from, sizeof w.from, fnv(&w.to, sizeof w.to, t.hash));
    }
    std::printf("clean %s, %s: %zu patches (%zu moved), %zu waves kept (%d played by none), %zu numbers deleted (%d "
                "held), %zu moves in the store; %d numbers unlike the rule, %d deletes unlike it, %d numbers the store "
                "holds unlike it, %d patches' numbers unlike it, %d states wrong, %d OSCs' waves not as the rewrite "
                "gives them, %ld bytes moved besides, %d empty numbers playing a wave, %d waves loaded unlike their "
                "files; hash %016llx\n",
                name.c_str(), setting.name, plan.patches.size(), cleaned->copied.size(), plan.waves.size(),
                t.keptUnused, plan.deleted.size(), t.heldDeleted, cleaned->moved.size(), t.numbersWrong,
                t.deletesWrong, t.heldWrong,
                t.patchesWrong, t.statesWrong, t.wavesWrong, t.bytesMoved, t.emptyPlaying, t.loadWrong,
                static_cast<unsigned long long>(t.hash));
    return t.numbersWrong + t.deletesWrong + t.heldWrong + t.patchesWrong + t.statesWrong + t.wavesWrong
           + (t.bytesMoved != 0) + t.emptyPlaying + t.loadWrong;
}

// A project's source with every fifth patch number's file left out, so the renumbering has gaps to close: in 1 … 492,
// and in Rhythm mode's 493 … 512, which it leaves
class WithGaps final : public XtProjectSource {
public:
    explicit WithGaps(const XtProjectSource& source) : s(source) {}
    std::vector<XtProjectEntry> list(const std::string& folder) const override {
        std::vector<XtProjectEntry> out = s.list(folder);
        if (folder == "Patch")
            std::erase_if(out, [](const XtProjectEntry& e) { return xtSlotOfName(e.name).value_or(1) % kEvery == 0; });
        return out;
    }
    std::vector<uint8_t> read(const std::string& folder, const std::string& file) const override {
        return s.read(folder, file);
    }
private:
    static constexpr int kEvery = 5;
    const XtProjectSource& s;
};

// Each setting's clean of one project, read with its references; and of the same with gaps
int checkCleans(const std::string& name, const XtProjectSource& source) {
    const WithGaps gapped(source);
    const std::pair<std::string, const XtProjectSource*> cases[] = {
        { name, &source },
        { name + " with every fifth patch out", &gapped },
    };
    int wrong = 0;
    for (const auto& [caseName, caseSource] : cases) {
        XtProject project = xtProjectRead(*caseSource);
        xtProjectReadAllRefs(*caseSource, project);
        for (const CleanSetting& setting : kSettings) wrong += checkClean(caseName, *caseSource, project, setting);
    }
    return wrong;
}
} // namespace

int xtProjectCleanCheck(const std::string& rom, const XtDiskImage& disk) {
    const XtImageProject image(disk);
    int wrong = checkCleans("image Internal.prj", image);
    for (const auto& folder : xtProjectFoldersBeside(rom))
        wrong += checkCleans(folder.filename().string(), XtProjectFolder(folder));
    return wrong;
}
#endif
