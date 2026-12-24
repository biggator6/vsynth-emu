// What the VC-2's Multi Chord Memory is asked for: see Vc2ChordSettings.h (v808).
#include "Vc2ChordSettings.h"
#include "Vc2Params.h"
#include "Vc2PatchStore.h"
#include "XtArpeggioPatch.h"
#include <algorithm>

namespace {
constexpr int kState = 0x4b4, kNumber = 0x4b5, kStep1 = 0x4b7;   // [FW] a pattern line's IDs
constexpr int kPatchCategory = 0x12c;                            // [FW 0x8930bc02]
constexpr int kChordMotif = 5;                                   // [FW 0x8930cf8e] RHYTHM, whatever the patch's
// [FW 0x8930ce30] the patch's own that count
constexpr XtArpSettingId kPatchIds[] = {
    { 0x4ac, &XtArpSettings::duration },
    { 0x4ad, &XtArpSettings::shuffleRate },
    { 0x4ae, &XtArpSettings::shuffleRes },
    { 0x4af, &XtArpSettings::keyVelocity },
    { 0x4b0, &XtArpSettings::octave },
    { 0x4b2, &XtArpSettings::endPoint },
};
} // namespace

Vc2Chords vc2ChordsOf(const Vc2System& system) {
    Vc2Chords c;
    for (size_t name = 0; name < Vc2Chords::kNames; ++name)
        for (size_t n = 0; n < Vc2Chords::kNotes; ++n) {
            const int v = vc2SystemValue(system, Vc2SystemArea::kSystem, vc2ChordId(name, n));
            c.note[name][n] = static_cast<uint8_t>(std::clamp(v, 0, Vc2Chords::kOff));
        }
    return c;
}

Vc2ChordAsked vc2ChordAsked(const std::vector<uint8_t>& store, const Vc2System& system) {
    const auto value = [&store](int id, int line) {
        if (store.size() == static_cast<size_t>(kVc2StoreBytes)) return xtStoreValue(vc2Store(), store, id, line);
        const XtParamDesc* d = vc2ParamDesc(id);
        return d != nullptr ? d->def - d->centre : 0;
    };
    Vc2ChordAsked a;
    for (const XtArpSettingId& f : kPatchIds) a.settings.*f.field = value(f.id, 0);
    a.settings.motif = kChordMotif;
    a.settings.on = vc2SystemValue(system, Vc2SystemArea::kD, kVc2ChordSwitch) != 0;
    a.settings.hold = vc2SystemValue(system, Vc2SystemArea::kD, kVc2ChordHold);
    a.settings.grid = vc2SystemValue(system, Vc2SystemArea::kSystem, kVc2ChordGrid);
    a.pattern = xtArpPatternRead(value, kState, kNumber, kStep1);
    a.patchCategory = value(kPatchCategory, 0);
    a.chords = vc2ChordsOf(system);
    return a;
}
