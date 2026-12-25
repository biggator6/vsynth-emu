// The Patch Palette in its file: see Vc2PaletteStore.h (v814).  Checked against rom.4's own reads of the same records,
// and its own patch for a call, by xt_vc2patch (Vc2PaletteStoreCheck.cpp).
#include "Vc2PaletteStore.h"
#include "Vc2Params.h"
#include "XtFiles.h"
#include <algorithm>
#include <cstring>
#include <utility>

namespace {
constexpr int kMsb = 0x522, kLsb = 0x523, kProgram = 0x524, kMic = 0x525;   // [FW] an entry's IDs, after its Switch
constexpr int kEntryFirst = 0x521, kEntryLast = 0x525;
constexpr int kHeader = 0x30, kRecord = 4;          // [FW 0x89345870] the file's bytes before its first; one's
constexpr size_t kKindAt = 0x10, kCountAt = 0x23;   // the chunk's name; its count of entries, the last byte
constexpr char kKind[] = "VIPaVC_2";
constexpr size_t kFileBytes = kHeader + kVc2PaletteEntries * kRecord;
constexpr int kUserMsb = 87, kFirstBank = 64, kPrograms = 128;   // [FW 0x89318a20]
constexpr int kMics = 8;

// The file as a store: one section, an entry where a patch's store has a zone
constexpr XtPatchSectionDef kEntries[] = { { kEntryFirst, kEntryLast, kHeader, kRecord } };
const XtStoreLayout& paletteStore() {
    constexpr int kNoCosm = -1;
    static constexpr XtStoreLayout kStore { kEntries, kNoCosm, kNoCosm, 0, vc2ParamDesc, vc2TypedDesc };
    return kStore;
}

bool isPaletteFile(const std::vector<uint8_t>& file) {
    return file.size() >= kFileBytes && vc2ParamDesc(kEntryFirst) != nullptr
           && std::memcmp(file.data() + kKindAt, kKind, sizeof kKind - 1) == 0 && file[kCountAt] == kVc2PaletteEntries;
}
} // namespace

Vc2PatchCall vc2PatchCall(int patch) {
    if (patch < 1 || patch > kFirstBank + kPrograms * (kPrograms - 1)) return {};
    if (patch <= kFirstBank) return { kUserMsb, 0, patch - 1 };
    const int past = patch - kFirstBank - 1;
    return { kUserMsb, 1 + past / kPrograms, past % kPrograms };
}

int vc2PatchCalled(const Vc2PatchCall& call) {
    if (call.msb != kUserMsb) return 0;
    if (call.lsb == 0) return call.program < kFirstBank ? call.program + 1 : 0;
    return (call.lsb - 1) * kPrograms + kFirstBank + call.program + 1;
}

bool vc2PaletteRead(const std::vector<uint8_t>& file, Vc2PaletteKept& out) {
    if (!isPaletteFile(file)) return false;
    int at = 0;
    for (Vc2PaletteEntry& e : out) {
        const auto value = [&file, at](int id) { return xtStoreValue(paletteStore(), file, id, at); };
        e.patch = vc2PatchCalled({ value(kMsb), value(kLsb), value(kProgram) });
        e.mic = std::clamp(value(kMic), 1, kMics);
        ++at;
    }
    return true;
}

bool vc2PalettePut(const Vc2PaletteKept& kept, std::vector<uint8_t>& file) {
    if (!isPaletteFile(file)) return false;
    int at = 0;
    for (const Vc2PaletteEntry& e : kept) {
        const Vc2PatchCall call = vc2PatchCall(e.patch);
        const int mic = std::clamp(e.mic, 1, kMics);
        const std::pair<int, int> values[] = {
            { kMsb, call.msb }, { kLsb, call.lsb }, { kProgram, call.program }, { kMic, mic }
        };
        for (const auto& [id, value] : values)
            xtStoreRawPut(paletteStore(), file, id, at, 0, static_cast<uint32_t>(value));
        ++at;
    }
    return true;
}
