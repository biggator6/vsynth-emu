#pragma once
// An arpeggio's pattern between threads (v190; its own file from v741, which XtArpRecording reads by too): a word at a
// time, each word whole and no lock.  A reader between two stores can see words of both, as it can a patch's
// parameters, which its load moves one by one; whoever reads again after the store has the pattern whole.
#include "XtArpeggio.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>

class ArpPatternWords {
public:
    explicit ArpPatternWords(const XtArpPattern& first = {}) { store(first); }
    XtArpPattern load() const {
        std::array<uint32_t, kWords> w;
        for (size_t i = 0; i < kWords; ++i) w[i] = words_[i].load(std::memory_order_relaxed);
        XtArpPattern p;
        std::memcpy(&p, w.data(), sizeof p);
        return p;
    }
    void store(const XtArpPattern& p) {
        std::array<uint32_t, kWords> w;
        std::memcpy(w.data(), &p, sizeof p);
        for (size_t i = 0; i < kWords; ++i) words_[i].store(w[i], std::memory_order_relaxed);
    }

private:
    static_assert(sizeof(XtArpPattern) % sizeof(uint32_t) == 0, "the pattern goes in whole words");
    static constexpr size_t kWords = sizeof(XtArpPattern) / sizeof(uint32_t);
    std::array<std::atomic<uint32_t>, kWords> words_;
};
