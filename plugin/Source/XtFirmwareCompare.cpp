// xt_fw's modes that play a note: the firmware's SOLO encoder and player against XtSoloVoice (solocmp; soloplay
// writes the firmware's output), and its multi-band encoder, band rebuild and player against XtMbPlayer (bandcmp).
// Out of XtFirmware.cpp in v672, where the modes' command lines are listed; main is XtFirmwareCheck.cpp.
#ifdef XT_FW_MAIN
#include "XtFirmwareCheck.h"
#include "XtSoloVoice.h"
#include <string>
#include <unistd.h>

namespace {

// Denormals flushed, as the SH-4 does (FPSCR.DN = 1) and the plugin's audio thread does
void flushDenormals() {
#if defined(__aarch64__)
    uint64_t fpcr;
    __asm__ volatile("mrs %0, fpcr" : "=r"(fpcr));
    __asm__ volatile("msr fpcr, %0" : : "r"(fpcr | (1ull << 24)));
#endif
}

// The vpdt holds lengths only, so records must run from 0, back to back: the first that doesn't, or their count
size_t firstApart(const std::vector<XtRecord>& recs) {
    for (size_t i = 0; i < recs.size(); ++i) {
        const int expected = i ? recs[i - 1].start16 + recs[i - 1].len16 : 0;
        if (recs[i].start16 != expected) return i;
    }
    return recs.size();
}

// The plan as xtSynthEncode builds it from the encoder's records
XtSoloPlan planOf(const XtFwCheckWave& wave, const std::vector<XtRecord>& recs) {
    XtSoloPlan P;
    const long frames = wave.frames();
    const int16_t* pcm = wave.pcm();
    const bool stereo = wave.channels == 2;
    P.in.resize((size_t)frames);
    if (stereo) P.inR.resize((size_t)frames);
    for (long i = 0; i < frames; ++i) {
        P.in[(size_t)i] = (float)pcm[i * wave.channels] / 32768.0f;
        if (stereo) P.inR[(size_t)i] = (float)pcm[2 * i + 1] / 32768.0f;
    }
    for (size_t i = 0; i < recs.size(); ++i) {
        const double start = recs[i].start16 / 16.0;
        const double end = (i + 1 < recs.size()) ? recs[i + 1].start16 / 16.0 : (double)frames;
        P.segStart.push_back(start);
        P.segLen.push_back(std::max(1.0 / 16.0, end - start));
        P.voiced.push_back((recs[i].info & 4) != 0);
        P.info.push_back(recs[i].info);
    }
    return P;
}

// A note to play both ways: the wave, the note and how long
struct NoteCase {
    XtFwCheckWave wave;
    XtFwSoloNote note;
    int outFrames = 0;
};

// XtSoloVoice on the same records against the firmware's output: solocmp's line
void compareSolo(const NoteCase& c, const std::vector<XtRecord>& recs, const std::vector<float>& fw) {
    const XtFwSoloNote& note = c.note;
    const XtSoloPlan P = planOf(c.wave, recs);
    XtSoloVoice v;
    v.setRobot(note.robot);
    v.setLoop(note.loop);
    v.noteOn(P, note.pitch, note.formant, note.walk, note.energy);
    v.resetGain(1.0f / 65536.0f);   // as the firmware's here: unity in its int16 scale
    const auto onWalk = [&](float walk) { v.setRates(note.pitch, note.formant, walk); };
    const auto onGain = [&](float gain) { v.setGain(gain / 65536.0f); };
    float lr[64];
    XtFwCheckTally t;
    XtFwCheckChanges changes{ note };
    const long outFrames = c.outFrames;
    for (long done = 0; done < outFrames; done += 32) {
        changes.reach(done, onWalk, onGain);
        v.renderXt(lr, 32);
        t.addBlock(fw, done, outFrames, lr, xtFwCheckByFloat);
    }
    std::printf("%zu records, %ld frames: %ld different of %ld (signal rms %.4f)", recs.size(), outFrames,
                t.different, 2 * outFrames, t.rms(outFrames));
    const double level = 10.0 * std::log10(t.difference / std::max(t.signal, 1e-30));
    const char* more = ", max |firmware - port| %.3g, difference %.1f dB against the signal, first at %ld";
    if (t.different) std::printf(more, t.largest, level, t.first);
    std::printf("\n");
}

// XtMbPlayer on the firmware's bands of a wave of `type`, against the firmware's output: false if it could not play
bool compareBand(const NoteCase& c, int type, const std::vector<uint8_t>& vpdt, const std::vector<float>& fw,
                 XtFwCheckTally& t) {
    const XtFwSoloNote& note = c.note;
    XtMbBands b;
    if (!xtFwLoadBands(type, c.wave.pcm(), c.wave.frames(), c.wave.channels, b)) return false;
    XtMbWave w;
    w.vpdt = vpdt.data();
    w.vpdtBytes = vpdt.size();
    xtMbAttach(b, w);
    XtMbPlayer pl;
    pl.setLoop(note.loop);
    if (!pl.noteOn(w, type, note.pitch, note.walk)) {
        std::fprintf(stderr, "port note-on failed\n");
        return false;
    }
    const auto onWalk = [&](float walk) { pl.setRates(note.pitch, walk); };
    const auto onGain = [&](float gain) { pl.setGain(gain); };
    float blk[64];
    XtFwCheckChanges changes{ note };
    for (long done = 0; done < c.outFrames; done += 32) {
        changes.reach(done, onWalk, onGain);
        pl.block(blk);
        t.addBlock(fw, done, c.outFrames, blk, xtFwCheckByDouble);
    }
    return true;
}

} // namespace

void xtFwCheckExtra(XtFwSoloNote& note, const char* text) {
    XtLoop l;
    int on = 0;
    long at = 0;
    float value = 0;
    const char* loopForm = "loop:%d,%d,%d,%d,%d,%d,%d";
    if (std::sscanf(text, loopForm, &on, &l.fwdMode, &l.bwdMode, &l.fwdStart, &l.fwdEnd, &l.bwdStart, &l.bwdEnd) == 7) {
        l.on = on != 0;
        note.loop = l;
        return;
    }
    if (std::sscanf(text, "%ld:g%f", &at, &value) == 2) {
        note.gainAt.push_back({ at, value });
        return;
    }
    if (std::sscanf(text, "%ld:%f", &at, &value) == 2) note.walkAt.push_back({ at, value });
}

// xt_fw <rom> soloplay <samp> <channels> <R> <F> <walk> <energy> <frames> <out.f32> [extras], and solocmp without
// the output file
int xtFwCheckSolo(int argc, char** argv) {
    const bool compare = std::string(argv[2]) == "solocmp";
    alarm(120);   // a walk that never ends fails the check instead of hanging it
    flushDenormals();
    NoteCase c;
    XtFwSoloNote& note = c.note;
    const bool reals = xtFwCheckReals(argv, 5, { &note.pitch, &note.formant, &note.walk, &note.energy });
    if (!c.wave.read(argv[3], argv[4]) || !reals || !xtCheckInt(argv[9], c.outFrames)) {
        return xtFwCheckFailed(kXtFwCheckNotNumbers);
    }
    for (int a = compare ? 10 : 11; a < argc; ++a) {
        if (std::string(argv[a]) == "robot") note.robot = true;
        else xtFwCheckExtra(note, argv[a]);
    }
    std::vector<XtRecord> recs;
    const bool encoded = xtFwSoloEncode(c.wave.pcm(), (int)c.wave.frames(), recs, c.wave.channels);
    if (!encoded || recs.size() < 2) return xtFwCheckFailed("encode failed");
    if (const size_t apart = firstApart(recs); apart < recs.size()) {
        std::fprintf(stderr, "record %zu not contiguous\n", apart);
        return 1;
    }
    std::vector<float> fw;
    if (!xtFwSoloPlay(recs, c.wave.pcm(), c.wave.frames(), c.wave.channels, note, c.outFrames, fw)) {
        return xtFwCheckFailed("play failed");
    }
    if (!compare) return xtFwCheckWrite(argv[10], fw.data(), sizeof(float), fw.size()) ? 0 : 1;
    compareSolo(c, recs, fw);
    return 0;
}

// xt_fw <rom> bandcmp <3|5> <samp> <channels> <pitch> <walk> <frames> [extras]
int xtFwCheckBand(int argc, char** argv) {
    NoteCase c;
    int type = 0;
    const bool reals = xtFwCheckReals(argv, 6, { &c.note.pitch, &c.note.walk });
    const bool whole = xtCheckInt(argv[3], type) && xtCheckInt(argv[8], c.outFrames);
    if (!c.wave.read(argv[4], argv[5]) || !reals || !whole) return xtFwCheckFailed(kXtFwCheckNotNumbers);
    for (int a = 9; a < argc; ++a) xtFwCheckExtra(c.note, argv[a]);
    std::vector<uint8_t> vpdt;
    if (!xtFwEncodeMulti(type, c.wave.pcm(), c.wave.frames(), c.wave.channels, vpdt, 64)) {
        return xtFwCheckFailed("encode failed");
    }
    std::vector<float> fw;
    if (!xtFwBandPlay(type, c.wave.pcm(), c.wave.frames(), c.wave.channels, vpdt, c.note, c.outFrames, fw)) {
        return xtFwCheckFailed("firmware play failed");
    }
    XtFwCheckTally t;
    if (!xtMbLoadTables(argv[1]) || !compareBand(c, type, vpdt, fw, t)) return 1;
    const double level = 10.0 * std::log10(std::max(t.difference, 1e-30) / std::max(t.signal, 1e-30));
    const char* line = "%s, %ld frames: max |firmware - port| %.3g, difference %.1f dB against the signal (rms %.4f),"
                       " first at %ld\n";
    const char* kind = type == 5 ? "ENSEMBLE" : "BACKING";
    std::printf(line, kind, (long)c.outFrames, t.largest, level, t.rms(c.outFrames), t.first);
    return 0;
}
#endif
