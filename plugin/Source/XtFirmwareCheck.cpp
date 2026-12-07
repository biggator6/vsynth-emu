// xt_fw: the firmware's wave routines from the command line (XtFirmware.cpp, where each mode's command line is
// listed).  main and its table of modes, and the modes that write a file; the modes that compare the firmware with
// a port are XtFirmwareCompare.cpp.  Out of XtFirmware.cpp in v672.
#ifdef XT_FW_MAIN
#include "XtFirmwareCheck.h"
#include "XtSwitches.h"
#include <chrono>
#include <string>

namespace {

// xt_fw <rom> solo <samp>: the SOLO records, "start len info"
int soloRecords(int, char** argv) {
    XtFwCheckWave wave;
    wave.raw = xtFwCheckBytes(argv[3]);
    std::vector<XtRecord> recs;
    if (!xtFwSoloEncode(wave.pcm(), (int)wave.frames(), recs)) return 1;
    for (const XtRecord& r : recs) std::printf("%d\t%d\t%d\n", r.start16, r.len16, r.info);
    return 0;
}

// xt_fw <rom> import <samp> <channels> <rate> <out>: the WAV import's converter to 44.1 kHz
int importWave(int, char** argv) {
    XtFwCheckWave wave;
    int rate = 0;
    if (!wave.read(argv[3], argv[4]) || !xtCheckInt(argv[5], rate)) return xtFwCheckFailed(kXtFwCheckNotNumbers);
    std::vector<int16_t> out;
    if (!xtFwImport(wave.pcm(), wave.frames(), wave.channels, rate, out)) return 1;
    if (!xtFwCheckWrite(argv[6], out.data(), 2, out.size())) return 1;
    std::fprintf(stderr, "%ld frames in, %zu out\n", wave.frames(), out.size() / (size_t)wave.channels);
    return 0;
}

// A band wave's mode: its type, 3 or 5, and the wave after it on the command line
struct BandWave {
    int type = 0;
    XtFwCheckWave wave;

    bool read(char** argv) { return xtCheckInt(argv[3], type) && wave.read(argv[4], argv[5]); }
};

// xt_fw <rom> load <3|5> <samp> <channels> <out>: the six bands, one after another
int loadBands(int, char** argv) {
    BandWave in;
    if (!in.read(argv)) return xtFwCheckFailed(kXtFwCheckNotNumbers);
    XtMbBands b;
    if (!xtFwLoadBands(in.type, in.wave.pcm(), in.wave.frames(), in.wave.channels, b)) return 1;
    std::vector<int16_t> all;
    for (const auto& band : b.buf) all.insert(all.end(), band.begin(), band.end());
    if (!xtFwCheckWrite(argv[6], all.data(), 2, all.size())) return 1;
    for (int k = 0; k < 6; ++k) std::fprintf(stderr, "band %d: %ld frames\n", k, b.len[k]);
    return 0;
}

// xt_fw <rom> encode <3|5> <samp> <channels> <out.vpdt> [depth]: the multi-band encoder
int encodeBands(int argc, char** argv) {
    BandWave in;
    int depth = -1, events = 0;
    const bool depthRead = argc < 8 || xtCheckInt(argv[7], depth);
    if (!in.read(argv) || !depthRead) return xtFwCheckFailed(kXtFwCheckNotNumbers);
    std::vector<uint8_t> vpdt;
    if (!xtFwEncodeMulti(in.type, in.wave.pcm(), in.wave.frames(), in.wave.channels, vpdt, depth, &events)) {
        return xtFwCheckFailed("encode failed");
    }
    std::fprintf(stderr, "events %d\n", events);
    if (!xtFwCheckWrite(argv[6], vpdt.data(), 1, vpdt.size())) return 1;
    std::fprintf(stderr, "vpdt %zu bytes\n", vpdt.size());
    return 0;
}

// xt_fw <rom> play <3|5> <samp> <channels> <vpdt> <pitch> <walk> <out.f32>: bands from the firmware, then
// XtMbPlayer; float32 L/R pairs scaled to ±1
int playBands(int, char** argv) {
    BandWave in;
    float pitch = 0, walk = 0;
    if (!in.read(argv) || !xtFwCheckReals(argv, 7, { &pitch, &walk })) return xtFwCheckFailed(kXtFwCheckNotNumbers);
    const std::vector<uint8_t> vpdt = xtFwCheckBytes(argv[6]);
    XtMbBands b;
    if (!xtFwLoadBands(in.type, in.wave.pcm(), in.wave.frames(), in.wave.channels, b)) return 1;
    if (!xtMbLoadTables(argv[1])) return 1;
    XtMbWave w;
    w.vpdt = vpdt.data();
    w.vpdtBytes = vpdt.size();
    xtMbAttach(b, w);
    XtMbPlayer pl;
    if (!pl.noteOn(w, in.type, pitch, walk)) return 1;
    const long frames = std::lround((double)in.wave.frames() / walk);
    std::vector<float> out;
    float blk[64];
    for (long done = 0; done < frames; done += 32) {
        pl.block(blk);
        const long pairs = std::min(32L, frames - done);
        for (long i = 0; i < 2 * pairs; ++i) out.push_back(blk[i] / 32768.0f);
    }
    return xtFwCheckWrite(argv[9], out.data(), sizeof(float), out.size()) ? 0 : 1;
}

// A mode: its name, how many arguments the command line must have for it, and what runs it
struct Mode {
    const char* name;
    int args;
    int (*run)(int argc, char** argv);
};
constexpr Mode kModes[] = {
    { "solo", 4, soloRecords },       { "import", 7, importWave },     { "load", 7, loadBands },
    { "encode", 7, encodeBands },     { "soloplay", 11, xtFwCheckSolo }, { "solocmp", 10, xtFwCheckSolo },
    { "bandcmp", 9, xtFwCheckBand },  { "play", 10, playBands },
};

} // namespace

int main(int argc, char** argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: %s rom.2.bin solo samp.bin | load <3|5> samp.bin channels out\n", argv[0]);
        return 1;
    }
    if (!xtFwOpen(argv[1])) {
        std::fprintf(stderr, "cannot open %s\n", argv[1]);
        return 1;
    }
    if (xtSwitchNearest()) xtFwForceNearest(true);   // XT_ROUND=nearest, as Ghidra's emulator rounds
    const std::string name = argv[2];
    const auto t0 = std::chrono::steady_clock::now();
    const Mode* mode = std::ranges::find_if(kModes, [&](const Mode& m) { return name == m.name; });
    if (mode == std::end(kModes) || argc < mode->args) return 1;
    if (mode->run(argc, argv) != 0) return 1;
    std::fprintf(stderr, "%.3f s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    return 0;
}
#endif
