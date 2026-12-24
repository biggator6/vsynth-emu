// The Multi Chord Memory in a project's system file: see Vc2ChordStore.h (v809).  Checked against rom.4's own reads of the
// same record by xt_vc2chord (Vc2ChordStoreCheck.cpp).
#include "Vc2ChordStore.h"
#include "Vc2ChordSettings.h"
#include "Vc2Params.h"
#include "Vc2SystemStore.h"
#include <algorithm>
#include <cstring>

namespace {
constexpr size_t kModelAt = 2, kKindAt = 0x10;       // [FW 0x893448d6, 0x8934490a] the file's model; its chunk's name
constexpr char kModel[] = "VC20", kKind[] = "SYSaVC_2";
constexpr size_t kFromAt = 0x1b, kBytesAt = 0x1f;    // [FW] where the record starts, and its bytes: the words' last
constexpr size_t kHeader = 0x20;
constexpr size_t kFileBytes = kHeader + Vc2System::kRecordBytes;

bool isSystemFile(const std::vector<uint8_t>& file) {
    return file.size() >= kFileBytes && vc2ParamDesc(kVc2ChordFirst) != nullptr
           && std::memcmp(file.data() + kModelAt, kModel, sizeof kModel - 1) == 0
           && std::memcmp(file.data() + kKindAt, kKind, sizeof kKind - 1) == 0 && file[kFromAt] == kHeader
           && file[kBytesAt] == Vc2System::kRecordBytes;
}

Vc2System systemRecordIn(const std::vector<uint8_t>& file) {
    Vc2System s;
    std::copy_n(file.begin() + kHeader, Vc2System::kRecordBytes, s.bytes.begin() + Vc2System::kRecord);
    return s;
}
} // namespace

void vc2ChordsInto(Vc2System& system, const Vc2Chords& chords) {
    for (size_t name = 0; name < Vc2Chords::kNames; ++name)
        for (size_t n = 0; n < Vc2Chords::kNotes; ++n) {
            const int note = std::min<int>(chords.note[name][n], Vc2Chords::kOff);
            vc2SystemPut(system, Vc2SystemArea::kSystem, vc2ChordId(name, n), note);
        }
}

bool vc2ChordsRead(const std::vector<uint8_t>& file, Vc2ChordsKept& out) {
    if (!isSystemFile(file)) return false;
    const Vc2System s = systemRecordIn(file);
    out = { vc2ChordsOf(s), vc2SystemValue(s, Vc2SystemArea::kSystem, kVc2ChordGrid) };
    return true;
}

bool vc2ChordsPut(const Vc2ChordsKept& kept, std::vector<uint8_t>& file) {
    if (!isSystemFile(file)) return false;
    Vc2System s = systemRecordIn(file);
    vc2ChordsInto(s, kept.chords);
    vc2SystemPut(s, Vc2SystemArea::kSystem, kVc2ChordGrid, kept.grid);
    std::copy_n(s.bytes.begin() + Vc2System::kRecord, Vc2System::kRecordBytes, file.begin() + kHeader);
    return true;
}
