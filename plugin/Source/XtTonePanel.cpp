// xt_tone's zone case with the panel at any zone (XtToneCases.h, XT_TONE_MAIN only, v682).  The firmware is told the same
// zones as before; only where XtSynth keeps them moves: the case's own zone, zone 1, goes into the set beside the others,
// and the panel's zone comes onto the knobs and setSample.
#include "XtToneCases.h"

namespace {
constexpr int kCaseZone = 0;   // the case's own zone, zone 1: the knobs' and setSample's before the panel moves
}

std::shared_ptr<const XtSynth::Zones> XtTonePanel::put(XtSynth& syn, std::shared_ptr<XtSynth::Zones> zs, const Ctl& ctl,
                                                       int panel) {
    zs->ctl[kCaseZone] = ctl;
    const bool caseOnPanel = syn.panelZone == kCaseZone;
    for (int k = 0; k < 2; ++k) {
        if (syn.swapPending[k]) {                   // what the case just gave setSample
            zs->wave[kCaseZone][k] = syn.pending[k];
            zs->number[kCaseZone][k] = syn.pendingNumber[k];
        } else {                                    // what it gave before, where XtSynth now keeps it
            zs->wave[kCaseZone][k] = caseOnPanel ? syn.cur[k] : syn.zones->wave[kCaseZone][k];
            zs->number[kCaseZone][k] = caseOnPanel ? syn.curNumber[k] : syn.zoneNumber[kCaseZone][k];
        }
    }
    zs->panel = panel;
    for (int k = 0; k < 2; ++k)
        syn.setSample(zs->wave[panel][k], k, zs->number[panel][k]);
    return zs;
}

void XtTonePanel::caseSample(XtSynth& syn, std::shared_ptr<const XtEncoded> e, int osc, int number) {
    const int was = syn.panelZone;
    if (was != kCaseZone && syn.zones) {            // the zone case before left the panel on another zone
        auto back = std::make_shared<XtSynth::Zones>(*syn.zones);
        back->panel = kCaseZone;
        back->ctl[was] = syn.ctl;                   // what the panel's zone had, into the set as a move would leave it
        for (int k = 0; k < 2; ++k) {
            back->wave[was][k] = syn.cur[k];
            back->number[was][k] = syn.curNumber[k];
        }
        syn.setZones(back);
        syn.pickUpSample();                         // now, before the case's wave and knobs, nothing sounding
    }
    syn.setSample(std::move(e), osc, number);
}

void XtTonePanel::give(XtSynth& syn, const Ctl& ctl, bool zoneCase) {
    const bool moved = zoneCase && syn.pendingZones && syn.pendingZones->panel != kCaseZone;
    if (!moved) syn.setControls(ctl);               // as before v682: the knobs, then the zones
    if (zoneCase) syn.pickUpSample();
    if (moved) syn.setControls(knobs(syn, ctl));    // the zones first: the knobs the panel's zone's, its MOD block its own
}

Ctl XtTonePanel::knobs(const XtSynth& syn, const Ctl& ctl) {
    return syn.zones ? xtZoneOnCommon(syn.zones->ctl[syn.panelZone], ctl) : ctl;
}
