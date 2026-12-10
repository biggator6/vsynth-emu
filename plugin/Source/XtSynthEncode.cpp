// xtSynthEncode (XtEncoded.h): a wave encoded as the XT encodes it after its import.  Moved from XtSynth.cpp as it
// stood (v696, as the PREVIEW reached it: XtSynth.cpp was past the line limit), but its begun wave, which keeps the
// wave's samples (encodedOf).
#include "XtSynth.h"
#include "XtFirmware.h"
#include "XtSoloEncoder.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
// An encoded wave begun: its type, its frames, and its sample memory, the import's frames as the XT holds them, which the
// WAVE page's PREVIEW plays (v696; XtPreview.h)
std::shared_ptr<XtEncoded> encodedOf(int type, int64_t frames, const std::vector<int16_t>& samples) {
    auto e = std::make_shared<XtEncoded>();
    e->type = type;
    e->frames = (long)frames;
    e->samples = samples;
    return e;
}
}  // namespace

std::shared_ptr<XtEncoded> xtSynthEncode(const std::vector<std::vector<float>>& channels, double sampleRate,
                                         int type, int depth, std::string* err, int bits, const std::vector<int32_t>* events,
                                         const std::vector<uint8_t>* stored) {
    auto fail = [&](const char* m) -> std::shared_ptr<XtEncoded> { if (err) *err = m; return nullptr; };
    if (!xtSynthRomReady()) return fail("no firmware image (rom.2) loaded");
    if (channels.empty() || channels[0].size() < 64) return fail("sample too short");
    if (type != 0 && type != 1 && type != 3 && type != 5) return fail("unknown encode type");
    const int ch = channels.size() >= 2 ? 2 : 1;
    const int irate = (int)std::lround(sampleRate);
    std::vector<int16_t> pcm = xtSynthImport(channels, sampleRate, bits);   // interleaved, at 44.1 kHz
    const int64_t frames = (int64_t)(pcm.size() / (size_t)ch);   // v493: frames·16 passes 2^31 past 50.7 minutes

    auto E = encodedOf(type, frames, pcm);
    // A SOLO wave's own events as the markers the detection would leave (in samples, the first 0, the last the end), when they fit
    // this audio: a V-Trainer wave's can fall between samples, which the markers can't hold (they're taken down to one)
    std::vector<uint32_t> marks;
    if (events && events->size() >= 2 && irate == 44100 && events->front() == 0 && (long)events->back() == frames * 16)
        for (int32_t e : *events) marks.push_back(marks.empty() || (uint32_t)(e / 16) > marks.back() ? (uint32_t)(e / 16) : marks.back());
    const bool own = !marks.empty();
    // A wave's own vpdt, played as it is when its events fit this audio: from 0 to the end (frames·16), never back (two at the end are the
    // XT's own, on 18 of the image's waves), in the type's layout (a SOLO event every 10 or 16 halfwords from 8, a band one every 0x2e or
    // 0x58 from 14; its position a word on).  A SOLO wave's may fall between samples (V-Trainer 1.00's, VP9SAMnoise1's) and its records must
    // reach its last event, or stop short of it with the terminator past it, as the player walks them (xtSoloReadVpdt; preset 270's stop
    // 18/16 short).  A band wave's must be on whole samples: no band wave there is has one between them, so the band player's way with one
    // isn't checked.  Every V-Synth wave there is plays as it is (HARDWARE_FIRMWARE.md, v158–v160)
    bool fits = false;
    if (stored && irate == 44100 && type != 0 && stored->size() >= 64) {
        const auto r32 = [&](size_t o) { uint32_t x = 0; if (o + 4 <= stored->size()) std::memcpy(&x, stored->data() + o, 4); return x; };
        const uint32_t nev = r32(8) >> 16, st = type == 1 ? (ch == 2 ? 16 : 10) : (ch == 2 ? 0x58 : 0x2e), first = type == 1 ? 8 : 14;
        fits = nev >= 2 && nev < 4096 && (st * (nev - 1) + first) * 2 + 8 <= stored->size() && r32(first * 2 + 4) == 0
            && (int64_t)r32((st * (nev - 1) + first) * 2 + 4) == frames * 16;
        for (uint32_t e = 1; fits && e < nev; ++e) fits = r32((st * e + first) * 2 + 4) >= r32((st * (e - 1) + first) * 2 + 4);
        for (uint32_t e = 0; fits && type != 1 && e < nev; ++e) fits = r32((st * e + first) * 2 + 4) % 16 == 0;
    }
    if (type == 0 || type == 1) {
        // LITE (0) is the samples alone, as the XT keeps them: no analysis, so nothing to encode.
        // A stereo SOLO wave has the encoder's stereo mode, one list of records from both
        // channels (0x8951e120(3)); the player reads both through it (0x8950d1f0).
        XtSoloPlan& P = E->solo;
        P.in.resize((size_t)frames);
        if (ch == 2) P.inR.resize((size_t)frames);
        for (long i = 0; i < frames; ++i) {
            P.in[(size_t)i] = (float)pcm[(size_t)(i * ch)] / 32768.0f;
            if (ch == 2) P.inR[(size_t)i] = (float)pcm[(size_t)(2 * i + 1)] / 32768.0f;
        }
        E->channels = ch;
        if (type == 0) return E;
        // The attacks first: the XT's detection at the Encode Depth (as a band wave's), or the wave's own events.  With any, the XT's
        // own SOLO encode (0x89515e28) in the interpreter splits the records at them, and its vpdt gives the records, the events and
        // the segments.  With none, the port: the same records as the firmware's, laid out with no event between the start and the end.
        std::vector<XtRecord> recs;
        std::vector<uint8_t> vp;
        if (fits && xtSoloReadVpdt(*stored, ch, recs, P) && P.evPos.size() >= 2 && (long)P.evPos.back() == frames * 16) { vp = *stored; E->stored = true; }
        else { recs.clear(); P.evPos.clear(); P.evKind.clear(); P.evSeg.clear(); P.evRec.clear(); P.evRecStart.clear(); P.segPos.clear(); P.segRec.clear(); P.segFirst.clear(); }
        const bool xt = E->stored || ((own ? marks.size() > 2 : depth >= 0)
            && xtFwEncodeSolo(pcm.data(), frames, ch, depth, vp, nullptr, true, own ? &marks : nullptr) && xtSoloReadVpdt(vp, ch, recs, P) && P.evPos.size() > 2);
        if (!xt) {
            recs = xtSoloEncode(pcm.data(), (int)frames, ch);
            if (recs.size() < 2) return fail("SOLO encoder found no records");
            uint8_t ev[4][kXtFwSoloEventBytes];
            xtFwSoloImage(recs, frames, ch, XtLoop{}, vp, ev);
            std::vector<XtRecord> back;
            if (!xtSoloReadVpdt(vp, ch, back, P)) return fail("SOLO layout unreadable");
        }
        if (recs.size() < 2) return fail("SOLO encoder found no records");
        E->vpdt = std::move(vp);
        E->vpnoCount = (int)P.evPos.size();            // its events in order, as the XT's import writes them
        for (int k = 0; k < E->vpnoCount; ++k) E->vpno.push_back((uint16_t)k);
        const size_t nc = recs.size();
        P.segStart.resize(nc); P.segLen.resize(nc); P.voiced.resize(nc); P.info.resize(nc);
        for (size_t i = 0; i < nc; ++i) {
            P.segStart[i] = recs[i].start16 / 16.0;
            // the last a vpdt's own length (preset 270's stops short of the wave's end), the port's encoder's to the end
            const double end = (i + 1 < nc) ? recs[i + 1].start16 / 16.0 : xt ? (recs[i].start16 + recs[i].len16) / 16.0 : (double)frames;
            P.segLen[i] = std::max(1.0 / 16.0, end - P.segStart[i]);
            P.voiced[i] = (recs[i].info & 4) != 0;
            P.info[i] = recs[i].info;
        }
        E->channels = ch;
    } else {
        // A band wave on its own vpdt, or the detection's encode: its own events alone can't be given, as the band encode also reads
        // each marker's second word, which the detection takes from the audio and the file doesn't keep (HARDWARE_FIRMWARE.md, "A wave's own events")
        if (fits) { E->vpdt = *stored; E->stored = true; }
        else if (!xtFwEncodeMulti(type, pcm.data(), frames, ch, E->vpdt, depth)) return fail("multi-band encoder failed");
        if (!xtFwLoadBands(type, pcm.data(), frames, ch, E->bands)) return fail("band rebuild failed");
        E->wave.vpdt = E->vpdt.data();
        E->wave.vpdtBytes = E->vpdt.size();
        xtMbAttach(E->bands, E->wave);
        E->channels = ch;
        // its events in order (the XT's import writes the same `vpno`): the vpdt's count is u32[2]'s high half
        uint32_t w2 = 0;
        if (E->vpdt.size() >= 12) std::memcpy(&w2, E->vpdt.data() + 8, 4);
        E->vpnoCount = (int)(w2 >> 16);
        for (int k = 0; k < E->vpnoCount; ++k) E->vpno.push_back((uint16_t)k);
    }
    return E;
}
