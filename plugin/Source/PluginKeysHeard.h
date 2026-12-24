#pragma once
// The keys the part was sent, as the editor hears of them (v809: the chord card's entry): the audio thread writes each
// note's on or off into a ring, the editor reads on from where it last read, on its timer.  Neither waits; an editor that
// falls a whole ring behind loses the oldest.
#include <array>
#include <atomic>
#include <cstdint>

class PluginKeysHeard final {
public:
    static constexpr uint32_t kKept = 256;
    struct Key {
        int note = 0;
        bool down = false;
    };
    // The audio thread
    void heard(int note, bool down) {
        const uint32_t at = count_.load(std::memory_order_relaxed);
        const int word = (note & kNoteBits) | (down ? kDown : 0);
        ring_[at % kKept].store(static_cast<uint8_t>(word), std::memory_order_relaxed);
        count_.store(at + 1, std::memory_order_release);
    }
    // The editor: how many there have been, and `take(Key)` for each since `from`; where the next read goes on from
    uint32_t count() const { return count_.load(std::memory_order_acquire); }
    template <class Take>
    uint32_t since(uint32_t from, Take take) const {
        const uint32_t to = count();
        for (uint32_t at = to - from > kKept ? to - kKept : from; at != to; ++at) {
            const int word = ring_[at % kKept].load(std::memory_order_relaxed);
            take(Key { word & kNoteBits, (word & kDown) != 0 });
        }
        return to;
    }

private:
    static constexpr int kDown = 0x80, kNoteBits = 0x7f;
    std::array<std::atomic<uint8_t>, kKept> ring_ {};
    std::atomic<uint32_t> count_ { 0 };
};
