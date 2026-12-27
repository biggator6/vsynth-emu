#pragma once
#include <atomic>

// What a thread allocates and frees while it counts, by the program's own operator new and delete (TestAllocations.cpp,
// which a program that counts links; moved from Vc2PlayRun.cpp as it stood, v664): the news and deletes made on the
// thread between counting() set and cleared, as processBlock's own calls are.
struct Allocations {
    static std::atomic<long>& made();
    static bool& counting();
    // The count since the last take, and none after
    static long take() { return made().exchange(0); }
    // Every call of the allocator itself while counting, malloc's and free's as well as new's and delete's (v665: a
    // juce::AudioBuffer's memory is malloc's, which made() never sees).  Counted only where the system's allocator
    // says its calls: watchHeap() starts it and says whether it can (macOS), so a check that needs it can say so.
    // watchHeap(false) ends it, which a program does before its threads end: a thread's own teardown frees memory.
    static bool watchHeap(bool on = true);
    static std::atomic<long>& heapEvents();
    // One thread's stretch at a time: the hook knows it by its handle, not by counting(), whose first touch on a thread
    // allocates and would call the hook again without end (v721: a processor's threads started while it watched)
    static void heapThread(bool counts);
    static long takeHeap() { return heapEvents().exchange(0); }
};

// A stretch of this thread counted: from its making to its end
struct CountingAllocations {
    CountingAllocations() {
        Allocations::counting() = true;
        Allocations::heapThread(true);
    }
    ~CountingAllocations() {
        Allocations::heapThread(false);
        Allocations::counting() = false;
    }
    CountingAllocations(const CountingAllocations&) = delete;
    CountingAllocations& operator=(const CountingAllocations&) = delete;
};
