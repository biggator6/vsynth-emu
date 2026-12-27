// XtSynth's part of the WAVE page's PREVIEW (v696; XtPreview.h, XtPreviewAsk.h; HARDWARE_FIRMWARE.md {#wave-preview}):
// at each block, before the bus goes on (busOut), the editor's newest ask taken, the preview's block played on the
// sample memory of the wave the OSC plays, and what plays shown.  A wave swapped under it stops it first
// (pickUpSample), so it never reads a wave that's gone.  Nothing locks or allocates.
#include "XtSynth.h"

void XtSynth::previewBlock() {
    sampler.before(previewPlayer);   // v721: the sampler's take, played by the same one player
    const XtPreviewAsk::Ask a = previewAsk.take();
    if (a.kind == XtPreviewAsk::Kind::stop) previewPlayer.stop();
    if (a.kind == XtPreviewAsk::Kind::start) {
        const XtEncoded* e = cur[a.osc].get();
        const bool whole = e && (long)e->samples.size() >= e->frames * e->channels;
        XtPreview::Wave w;
        if (whole) w = { e->samples.data(), e->channels, e->frames };
        if (previewPlayer.start(w, a.from, a.to)) {   // none: no wave there, nothing started
            previewOsc = a.osc;
            sampler.playerTaken();
        }
    }
    previewPlayer.block();
    previewAsk.show(previewPlayer.playing() && !sampler.playing() ? previewOsc : -1, previewPlayer.place());
}
