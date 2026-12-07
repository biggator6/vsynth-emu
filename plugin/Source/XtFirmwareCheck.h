// What xt_fw's modes share (XtFirmwareCheck.cpp, XtFirmwareCompare.cpp; XT_FW_MAIN, v672): a wave given as a file
// of int16, a command line's numbers, a note's changes by frame, and the tally of the firmware against a port.
#pragma once
#include "XtCheckCalls.h"
#include "XtFirmware.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <vector>

// A file's bytes; none if it can't be read
inline std::vector<uint8_t> xtFwCheckBytes(const char* path) {
    std::ifstream f(path, std::ios::binary);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

// `count` items of `size` bytes as a file: false if it can't be made or written whole
inline bool xtFwCheckWrite(const char* path, const void* data, size_t size, size_t count) {
    FILE* f = std::fopen(path, "wb");
    if (!f) return false;
    const bool whole = std::fwrite(data, size, count, f) == count;
    return std::fclose(f) == 0 && whole;
}

// A real number from a command line's argument: false if the text is not one
inline bool xtFwCheckReal(const char* text, float& value) {
    char* end = nullptr;
    value = (float)std::strtod(text, &end);
    return end != text && *end == 0;
}

// The real numbers of a command line from argument `at` on, one for each of `into`: false at the first that is not one
inline bool xtFwCheckReals(char** argv, int at, std::initializer_list<float*> into) {
    for (float* value : into) {
        if (!xtFwCheckReal(argv[at++], *value)) return false;
    }
    return true;
}

// A mode that could not run: what went wrong on stderr, and its exit code
inline int xtFwCheckFailed(const char* what) {
    std::fprintf(stderr, "%s\n", what);
    return 1;
}
inline constexpr const char* kXtFwCheckNotNumbers = "xt_fw: an argument is not the number it should be";

// A wave from the command line: interleaved int16 in a file, and its channels
struct XtFwCheckWave {
    std::vector<uint8_t> raw;
    int channels = 1;

    // False if the channel count is not 1 or 2; a file that can't be read is a wave of no frames, as it was
    bool read(const char* path, const char* channelText) {
        raw = xtFwCheckBytes(path);
        return xtCheckInt(channelText, channels) && (channels == 1 || channels == 2);
    }
    const int16_t* pcm() const { return reinterpret_cast<const int16_t*>(raw.data()); }
    long frames() const { return (long)(raw.size() / (2 * (size_t)channels)); }
};

// A note's walk and gain changes, each handed over once its frame is reached
struct XtFwCheckChanges {
    const XtFwSoloNote& note;
    size_t walk = 0, gain = 0;

    template <typename OnWalk, typename OnGain> void reach(long frame, OnWalk onWalk, OnGain onGain) {
        while (walk < note.walkAt.size() && note.walkAt[walk].first <= frame) onWalk(note.walkAt[walk++].second);
        while (gain < note.gainAt.size() && note.gainAt[gain].first <= frame) onGain(note.gainAt[gain++].second);
    }
};

// A port's sample in the firmware's ±1 scale, by float as xtFwSoloPlay's compare always took it and by double as
// xtFwBandPlay's did
inline double xtFwCheckByFloat(float v) {
    return (double)(v / 32768.0f);
}
inline double xtFwCheckByDouble(float v) {
    return v / 32768.0;
}

// The firmware's output against a port's, word for word
struct XtFwCheckTally {
    double largest = 0, signal = 0, difference = 0;
    long first = -1, different = 0;

    void add(double fw, double port, long frame) {
        const double d = std::fabs(fw - port);
        if (d > 0 && first < 0) first = frame;
        if (d > 0) ++different;
        largest = std::max(largest, d);
        signal += fw * fw;
        difference += d * d;
    }
    // A port's block of 32 L/R pairs from frame `done`, against the firmware's `fw`
    void addBlock(const std::vector<float>& fw, long done, long outFrames, const float* port, double (*scaled)(float)) {
        for (long i = 0; i < 32 && done + i < outFrames; ++i) {
            for (int k = 0; k < 2; ++k) add(fw[(size_t)(2 * (done + i) + k)], scaled(port[2 * i + k]), done + i);
        }
    }
    double rms(long outFrames) const { return std::sqrt(signal / std::max(1L, 2 * outFrames)); }
};

// A note's extras from the command line: "loop:on,fwdMode,bwdMode,fs,fe,bs,be", "frame:gGAIN", "frame:walk"
void xtFwCheckExtra(XtFwSoloNote& note, const char* text);
// The modes that compare (XtFirmwareCompare.cpp): 0 if run, 1 if not
int xtFwCheckSolo(int argc, char** argv);
int xtFwCheckBand(int argc, char** argv);
