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
};

// A stretch of this thread counted: from its making to its end
struct CountingAllocations {
    CountingAllocations() { Allocations::counting() = true; }
    ~CountingAllocations() { Allocations::counting() = false; }
    CountingAllocations(const CountingAllocations&) = delete;
    CountingAllocations& operator=(const CountingAllocations&) = delete;
};
