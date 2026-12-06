// xt_enc <rom.2.bin> <samp.bin (int16 LE)> [stereo] (XT_ENCODER_MAIN; out of XtSoloEncoder.cpp, v670): prints
// "start len info" (1/16 sample).  "stereo": interleaved L/R, in the XT's stereo mode.
// xt_enc <rom.2.bin> cmp <samp.bin[:2]> ... : against the firmware's encoder (rom.2 run in the interpreter), every
// record of each wave; :2 is stereo, the firmware's mode 3.  A wave the firmware has no result for (it reads
// outside memory: see spreadDrift) is said so, and the port's records still have to tile it.  Records can hide a
// filter's rounding, so its memory is compared too (xtSoloEncode's trace): said only when it differs.
#ifdef XT_ENCODER_MAIN
#include "XtSoloEncoder.h"
#include "XtFirmware.h"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

namespace {

// A wave's samples, whole frames only; empty if the file can't be read
std::vector<int16_t> encWave(const std::string& path, int channels) {
    std::vector<int16_t> x;
    std::ifstream f(path, std::ios::binary);
    int16_t s[2];
    const std::streamsize bytes = 2 * channels;
    while (f.read(reinterpret_cast<char*>(s), bytes)) x.insert(x.end(), s, s + channels);
    return x;
}

// From 0 with no gap, nothing going backward, up to the end of the wave at least.
bool encTiles(const std::vector<XtRecord>& r, int n) {
    if (r.empty()) return true;
    if (r[0].start16 != 0) return false;
    for (size_t i = 0; i < r.size(); ++i) {
        if (r[i].len16 < 0) return false;
        if (i + 1 < r.size() && r[i + 1].start16 != r[i].start16 + r[i].len16) return false;
    }
    return r.back().start16 + r.back().len16 >= n * 16;
}

bool sameRecord(const XtRecord& a, const XtRecord& b) {
    return a.start16 == b.start16 && a.len16 == b.len16 && a.info == b.info;
}

// What to say of the two encoders' memories: nothing when they are the same
std::string memorySaid(const std::vector<uint64_t>& portMem, const std::vector<uint64_t>& fwMem) {
    size_t step = 0;
    while (step < portMem.size() && step < fwMem.size() && portMem[step] == fwMem[step]) ++step;
    if (step >= portMem.size() && step >= fwMem.size()) return "";
    return ", MEMORY DIFFERENT from step " + std::to_string(step) + " (port " + std::to_string(portMem.size())
         + " steps, firmware " + std::to_string(fwMem.size()) + ")";
}

// The line for records that differ: how many, and the first
void sayDifferent(const std::string& spec, const std::vector<XtRecord>& port, const std::vector<XtRecord>& fw,
                  const char* tile) {
    size_t diff = 0, first = port.size();
    const size_t both = std::min(port.size(), fw.size());
    for (size_t i = both; i-- > 0;) {
        if (sameRecord(port[i], fw[i])) continue;
        ++diff;
        first = i;
    }
    if (first == port.size()) first = both;
    std::printf("enc %s: port %zu, firmware %zu records, %zu different, first at %zu", spec.c_str(), port.size(),
                fw.size(), diff, first);
    if (first < both)
        std::printf(": port %d %d 0x%x, firmware %d %d 0x%x", port[first].start16, port[first].len16,
                    port[first].info, fw[first].start16, fw[first].len16, fw[first].info);
    std::printf("%s\n", tile);
}

// One wave ("path" or "path:2") through both encoders, a line said
void compareWave(const std::string& spec) {
    const size_t colon = spec.rfind(":2");
    const bool stereo = colon != std::string::npos && colon + 2 == spec.size();
    const int channels = stereo ? 2 : 1;
    const std::vector<int16_t> x = encWave(stereo ? spec.substr(0, colon) : spec, channels);
    if (x.empty()) {
        std::printf("enc %s: cannot read\n", spec.c_str());
        return;
    }
    const int frames = (int)x.size() / channels;
    std::vector<uint64_t> portMem, fwMem;
    const std::vector<XtRecord> port = xtSoloEncode(x.data(), frames, channels, &portMem);
    std::vector<XtRecord> fw;
    const char* tile = encTiles(port, frames) ? "" : ", PORT DOES NOT TILE THE WAVE";
    if (!xtFwSoloEncode(x.data(), frames, fw, channels, &fwMem)) {
        std::printf("enc %s: firmware has no result, port %zu records%s\n", spec.c_str(), port.size(), tile);
        return;
    }
    if (port.size() == fw.size() && std::equal(port.begin(), port.end(), fw.begin(), sameRecord)) {
        std::printf("enc %s: %zu records identical%s%s\n", spec.c_str(), fw.size(),
                    memorySaid(portMem, fwMem).c_str(), tile);
        return;
    }
    sayDifferent(spec, port, fw, tile);
}

// xt_enc rom samp.bin [stereo]: the port's records
int printRecords(const char* path, int channels) {
    const std::vector<int16_t> x = encWave(path, channels);
    if (x.empty()) return 1;
    for (const XtRecord& r : xtSoloEncode(x.data(), (int)x.size() / channels, channels))
        std::printf("%d\t%d\t%d\n", r.start16, r.len16, r.info);
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: %s V-SynthXT.rom.2.bin samp.bin [stereo] | cmp samp.bin[:2] ...\n", argv[0]);
        return 1;
    }
    if (!xtLoadTables(argv[1])) {
        std::fprintf(stderr, "cannot read the low-pass table from %s\n", argv[1]);
        return 1;
    }
    if (std::string(argv[2]) != "cmp") {
        const bool stereo = argc > 3 && std::string(argv[3]) == "stereo";
        return printRecords(argv[2], stereo ? 2 : 1);
    }
    if (!xtFwOpen(argv[1])) return 1;
    for (int a = 3; a < argc; ++a) {
        compareWave(argv[a]);
        std::fflush(stdout);
    }
    return 0;
}
#endif
