// xt_files' imports (v605, XT_FILES_MAIN; its main is XtFilesCheck.cpp's): patches of one project brought into another
// by rom.2's Import Files (XtProjectImport.h), each plan held to what the task's routines say of it:
//   - the waves it marks are the model's references (xtPatchWaveRefs) of the patches asked for, read independently;
//   - each wave's and patch's new number free where it goes, the numbers rising, none passing a free number over;
//   - each wave's file the one at its old number where it comes from (none counted, for a number with none);
//   - each patch's new file, read again, its PCM OSCs at their waves' new numbers and its other OSCs at 0, and every
//     other byte of its store as the source's;
// and the imports that can't fit refused: too few patch numbers, too few wave numbers.
#ifdef XT_FILES_MAIN
#include "XtProjectCheck.h"
#include "XtProjectImport.h"
#include "XtFiles.h"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <set>
#include <string_view>

namespace {
using xtfile::fnv;

// What one import's line counts
struct ImportTally {
    int marksDifferent = 0, numbersWrong = 0, filesWrong = 0, wavesWrong = 0, noFile = 0;
    long bytesMoved = 0;
    uint64_t hash = 0xcbf29ce484222325ull;
};

// One import to check: its line's name, the project the patches come from and its source, the patches, the project
// they go into, and what the import should say of the room there
struct ImportCase {
    std::string name;
    const XtProjectSource& source;
    const XtProject& from;
    std::vector<int> slots;
    const XtProject& to;
    XtImportRoom expected;
};

// The store of the patch at number `slot` where the case's patches come from
std::vector<uint8_t> sourceStoreAt(const ImportCase& c, int slot) {
    return xtPatchStoreOf(c.source.read("Patch", xtProjectPatchAt(c.from, slot)->file));
}

// Whether a new file's name, read back, holds its number and the name and extension of the file it comes from
bool namedAs(const std::string& newFile, int number, const std::string& file) {
    namespace fs = std::filesystem;
    return xtSlotOfName(newFile) == number && xtNameOfFile(newFile) == xtNameOfFile(file)
           && fs::path(newFile).extension() == fs::path(file).extension();
}

// The numbers a list takes, free where `taken` says, rising, each the lowest free past the last; how many aren't
int numbersWrong(const std::vector<int>& numbers, const std::function<bool(int)>& taken) {
    int wrong = 0, last = 0;
    for (const int n : numbers) {
        bool passed = false;
        for (int k = last + 1; k < n; ++k) passed = passed || !taken(k);
        wrong += taken(n) || n <= last || passed;
        last = n;
    }
    return wrong;
}

// The waves marked against the model's references of every patch asked for
int marksDifferent(const ImportCase& c, const XtImportPlan& plan) {
    std::set<int> model, marked;
    for (const int slot : c.slots)
        for (const XtWaveRef& r : xtPatchWaveRefs(sourceStoreAt(c, slot))) model.insert(r.wave);
    for (const XtImportWave& w : plan.waves) marked.insert(w.from);
    std::vector<int> apart;
    std::ranges::set_symmetric_difference(model, marked, std::back_inserter(apart));
    return static_cast<int>(apart.size());
}

// One patch brought in against its source: each OSC's wave as the rewrite gives it, then every other byte
void comparePatch(const std::vector<uint8_t>& was, const XtImportPatch& patch, const std::vector<int>& newNumber,
                  ImportTally& t) {
    std::vector<uint8_t> now = xtPatchStoreOf(patch.bytes), before = was;
    if (now.size() != before.size()) {
        ++t.wavesWrong;
        return;
    }
    for (int zone = 0; zone < kXtStoreZones; ++zone)
        for (int osc = 0; osc < kXtOscs; ++osc) {
            const int old = xtPatchWaveNumber(was, zone, osc);
            const bool pcm = xtPatchOscType(was, zone, osc) == kXtOscPcm;
            const int expected = pcm && old > 0 ? newNumber[static_cast<size_t>(old)] : 0;
            t.wavesWrong += xtPatchWaveNumber(now, zone, osc) != expected;
            for (std::vector<uint8_t>* s : { &before, &now })
                xtStoreRawPut(xtVSynthStore(), *s, xtOscId(osc, kXtOscWaveAt), zone, 0, 0);
        }
    t.bytesMoved += xtfile::storeBytesApart(before, now);
}

// A plan that fits held to the task's routines; its counts
ImportTally tallyPlan(const ImportCase& c, const XtImportPlan& plan) {
    ImportTally t;
    t.marksDifferent = marksDifferent(c, plan);
    std::vector<int> waveNumbers, patchNumbers, newNumber(static_cast<size_t>(kXtProjectWaves) + 1, 0);
    for (const XtImportWave& w : plan.waves) {
        waveNumbers.push_back(w.to);
        newNumber[static_cast<size_t>(w.from)] = w.to;
        const XtProjectWave* file = xtProjectWaveAt(c.from, w.from);
        t.noFile += file == nullptr;
        t.filesWrong += (file ? file->file : std::string()) != w.file || (file && !namedAs(w.newFile, w.to, w.file));
        t.hash = fnv(&w.from, sizeof w.from, fnv(&w.to, sizeof w.to, t.hash));
    }
    for (const XtImportPatch& p : plan.patches) {
        patchNumbers.push_back(p.to);
        t.filesWrong += !namedAs(p.newFile, p.to, xtProjectPatchAt(c.from, p.from)->file);
        comparePatch(sourceStoreAt(c, p.from), p, newNumber, t);
        t.hash = fnv(p.bytes.data(), p.bytes.size(), fnv(&p.to, sizeof p.to, t.hash));
    }
    t.numbersWrong = numbersWrong(waveNumbers, [&c](int n) { return xtProjectWaveAt(c.to, n) != nullptr; })
                     + numbersWrong(patchNumbers, [&c](int n) { return xtProjectPatchAt(c.to, n) != nullptr; });
    return t;
}

// One import and its line; how many came out wrong
int checkImport(const ImportCase& c) {
    std::string why;
    const auto plan = xtProjectImport(c.source, c.from, c.slots, c.to, &why);
    if (!plan || plan->room != c.expected) {
        std::printf("import %s: %s\n", c.name.c_str(), plan ? "not as expected" : why.c_str());
        return 1;
    }
    if (c.expected != XtImportRoom::fits) {
        std::printf("import %s: refused, too few %s numbers free\n", c.name.c_str(),
                    c.expected == XtImportRoom::noPatchNumbers ? "patch" : "wave");
        return 0;
    }
    const ImportTally t = tallyPlan(c, *plan);
    std::printf("import %s: %zu patches (%d passed over), %zu waves marked (%d with no file); %d marks unlike the "
                "model's references, %d numbers taken, falling or past a free one, %d files not the source's or not "
                "named by it, %d "
                "OSCs' waves not as the rewrite gives them, %ld bytes moved besides; hash %016llx\n",
                c.name.c_str(), plan->patches.size(), plan->passedOver, plan->waves.size(), t.noFile,
                t.marksDifferent, t.numbersWrong, t.filesWrong, t.wavesWrong, t.bytesMoved,
                static_cast<unsigned long long>(t.hash));
    return t.marksDifferent + t.numbersWrong + t.filesWrong + t.wavesWrong + (t.bytesMoved != 0);
}

// A project's patch numbers, each once, the first `most`
std::vector<int> patchNumbersOf(const XtProject& p, size_t most) {
    std::vector<int> out;
    for (const XtProjectPatch& patch : p.patches)
        if (out.size() < most && (out.empty() || out.back() != patch.slot)) out.push_back(patch.slot);
    return out;
}
} // namespace

int xtProjectImportCheck(const std::string& rom, const XtDiskImage& disk) {
    constexpr size_t kSome = 40, kAll = 1000;   // the image's first 40 patches, into a project with room for them
    const XtImageProject image(disk);
    const XtProject internal = xtProjectRead(image), empty;
    XtProject wavesFull;   // a project whose every wave number is held
    for (int n = 1; n <= kXtProjectWaves; ++n) wavesFull.waves.push_back({ n, "", "", XtWaveKind::xt, 0, 0 });
    const std::vector<int> all = patchNumbersOf(internal, kAll), some = patchNumbersOf(internal, kSome);
    int wrong = checkImport({ "image Internal.prj into a new project", image, internal, all, empty,
                              XtImportRoom::fits });
    for (const auto& folder : xtProjectFoldersBeside(rom)) {
        const XtProjectFolder source(folder);
        const XtProject p = xtProjectRead(source);
        const std::string name = folder.filename().string();
        const std::vector<int> own = patchNumbersOf(p, kAll);
        wrong += checkImport({ name + " into a new project", source, p, own, empty, XtImportRoom::fits });
        wrong += checkImport({ "image Internal.prj's first 40 into " + name, image, internal, some, p,
                               XtImportRoom::fits });
        wrong += checkImport({ "image Internal.prj into " + name, image, internal, all, p,
                               XtImportRoom::noPatchNumbers });
        wrong += checkImport({ name + " into image Internal.prj", source, p, own, internal,
                               XtImportRoom::noPatchNumbers });
        wrong += checkImport({ name + " into a project of 999 waves", source, p, own, wavesFull,
                               XtImportRoom::noWaveNumbers });
    }
    return wrong;
}
#endif
