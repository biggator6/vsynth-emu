// A project loaded by rom.2's own project load, in the interpreter: see XtFwLoad.h (v608).
#include "XtFwLoad.h"
#include "Vc2BootFiles.h"
#include "Vc2WaveBootKernel.h"
#include "XtFiles.h"
#include "XtFwMachine.h"
#include "XtFwPatchMachine.h"
#include "XtFwWaveFile.h"
#include "XtFwWaveLoad.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <limits>

using xtfile::fail;

namespace {
// [FW] the load's three walks, in the task's order (0x8948d310), each answering 1 when its folder is loaded
struct Walk {
    uint32_t at;
    const char* what;
};
constexpr std::array<Walk, 3> kWalks { { { 0x89496c40, "the links' walk" }, { 0x89496e30, "the waves' walk" },
                                         { 0x894906f0, "the patches' walk" } } };
constexpr uint32_t kWalked = 1;
// The steps a walk may run, from the most each project's took (v608, measured): the waves' walk 283 M on Emu_test.prj's
// 79 waves with their samples, 3.6 M a wave; the links' 3.1 M on the image's 224 links; the patches' 52 M on its 512
// patches.  999 such waves would take 3.6 G steps, so a walk is given 4e9, 15 s at the interpreter's 275 M a second.
constexpr uint64_t kWalkSteps = 4'000'000'000ull;
// [FW] the static initializers the folder lists need, which C start-up runs on the XT (its table at 0x897efea4, a row
// of three words each, in this order) and the harness's machine doesn't: the lists' (0x8949d370: 0x89ce1c60 and
// 0x89ce1cb0, the walks', each made by 0x8949b8a0, its destructor registered) and their nodes' pool's (0x8949d840: a
// free list over 0x89ce1d08; without it a list's insert, 0x8949c0a0, waits for a node for ever)
constexpr std::array<uint32_t, 2> kStartUp { 0x8949d370, 0x8949d840 };
// A file's FAT attributes as the kernel's stat gives them: none of the bits the lists' filters read (0x0e hidden,
// system, a volume; 0x10 a folder)
constexpr uint8_t kFileAttributes = 0;

// The part of `path` past the project's folder, or none for a path outside it
std::optional<std::string> inProject(const std::string& path) {
    const std::string root = kXtFwProjectPath;
    if (!path.starts_with(root)) return std::nullopt;
    return path.substr(root.size());
}

// The project's folders as the kernel's calls reach them: kXtFwProjectPath its own, and its Wave and Patch below it.
// Each file has its long name alone: its 8.3 name, which FAT makes when the file is written, the model can't know
// [gap]; rom.2's list reads it only for a name whose extension has five letters or more (0x8949d3d0)
class ProjectDrive final : public Vc2BootFiles {
public:
    explicit ProjectDrive(const XtProjectSource& s) : source(s) {}
    bool file(const std::string& path, std::vector<uint8_t>& out) const override;
    bool folder(const std::string& path, std::vector<Vc2BootEntry>& out) const override;
    const std::string& lastFile() const { return last; }   // the last file opened, as the project's folder holds it

private:
    const XtProjectSource& source;
    mutable std::string last;
};

bool ProjectDrive::folder(const std::string& path, std::vector<Vc2BootEntry>& out) const {
    auto name = inProject(path);
    if (!name) return false;
    if (!name->empty() && name->back() == '\\') name->pop_back();
    if (name->find('\\') != std::string::npos) return false;
    out.clear();
    for (const XtProjectEntry& e : source.list(*name)) {
        const auto size = static_cast<uint32_t>(std::min<uintmax_t>(e.bytes, std::numeric_limits<uint32_t>::max()));
        out.push_back({ e.name, "", kFileAttributes, size });
    }
    return true;
}

bool ProjectDrive::file(const std::string& path, std::vector<uint8_t>& out) const {
    const auto in = inProject(path);
    if (!in) return false;
    last = *in;
    const size_t sep = in->rfind('\\');
    const std::string folder = sep == std::string::npos ? "" : in->substr(0, sep);
    const std::string name = sep == std::string::npos ? *in : in->substr(sep + 1);
    const std::vector<XtProjectEntry> listed = source.list(folder);
    if (std::ranges::find(listed, name, &XtProjectEntry::name) == listed.end()) return false;
    out = source.read(folder, name);
    return true;
}
} // namespace

std::optional<XtFwLoaded> xtFwLoadProject(const XtProjectSource& source, const std::vector<uint8_t>& empty,
                                          std::string* why, const std::vector<int>& write) {
    const auto m = xtFwPatchMachine(empty, why);
    if (!m) return std::nullopt;
    Sh4& c = m->cpu;
    const std::vector<std::vector<uint8_t>> bank(static_cast<size_t>(kXtProjectPatches), empty);
    if (!xtFwPutBank(c, bank, why) || !xtfw::makeStore(c, why)) return std::nullopt;
    const ProjectDrive drive(source);
    Vc2WaveBoot::Kernel kernel(drive);
    kernel.serve(c);
    xtFwAnswerProject(c);
    for (const uint32_t init : kStartUp)
        if (!c.call(init, {}, xtfw::kStack)) {
            xtFwCallFailed(why, "a folder list's initializer", c);
            return std::nullopt;
        }
    for (const Walk& w : kWalks) {
        uint32_t r0 = 0;
        if (!c.call(w.at, {}, xtfw::kStack, &r0, kWalkSteps)) {
            char where[48];
            std::snprintf(where, sizeof where, " (pc %08x, pr %08x)", c.pc, c.pr);
            xtFwCallFailed(why, (std::string(w.what) + where).c_str(), c);
            return std::nullopt;
        }
        if (r0 != kWalked) return XtFwLoaded { {}, {}, static_cast<int32_t>(r0), drive.lastFile(), {} };
    }
    if (!kernel.refused.empty()) {
        fail(why, ("the load refused " + kernel.refused).c_str());
        return std::nullopt;
    }
    auto waves = xtFwSaveWavesOn(c, why);
    auto patches = waves ? xtFwSavePatchesOn(c, why) : std::nullopt;
    if (!patches) return std::nullopt;
    XtFwLoaded loaded { std::move(*patches), std::move(*waves), 0, "", {} };
    for (const std::string& name : loaded.waves) {
        const auto number = xtSlotOfName(name);
        if (!number || std::ranges::find(write, *number) == write.end()) continue;
        if (!xtFwWriteWaveOn(c, xtfw::waveKey(*number), loaded.written[*number], why)) return std::nullopt;
    }
    return loaded;
}
