// The program's own operator new and delete, counting for TestAllocations.h (moved from Vc2PlayRun.cpp, v664).
#include "TestAllocations.h"
#include <cstdint>
#include <cstdlib>
#include <new>

std::atomic<long>& Allocations::made() {
    static std::atomic<long> n { 0 };
    return n;
}

bool& Allocations::counting() {
    thread_local bool on = false;
    return on;
}

namespace {
void* taken(std::size_t n) {
    if (Allocations::counting()) ++Allocations::made();
    void* p = std::malloc(n != 0 ? n : 1);
    if (p == nullptr) std::abort();
    return p;
}

void given(void* p) noexcept {
    if (Allocations::counting() && p != nullptr) ++Allocations::made();
    std::free(p);
}
} // namespace

#if defined(__APPLE__)
#include <pthread.h>
// macOS's allocator calls this, when set, at every malloc, calloc, realloc and free (libmalloc's stack logging hook)
using MallocLogger = void(uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t);
extern "C" MallocLogger* malloc_logger;

namespace {
std::atomic<pthread_t> heapCounted { nullptr };   // the thread in a stretch

void heapEvent(uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t) {
    if (heapCounted.load(std::memory_order_relaxed) == pthread_self()) ++Allocations::heapEvents();
}
} // namespace

bool Allocations::watchHeap(bool on) {
    malloc_logger = on ? heapEvent : nullptr;
    return true;
}

void Allocations::heapThread(bool counts) {
    heapCounted.store(counts ? pthread_self() : nullptr, std::memory_order_relaxed);
}
#else
void Allocations::heapThread(bool) {}
bool Allocations::watchHeap(bool) { return false; }
#endif

std::atomic<long>& Allocations::heapEvents() {
    static std::atomic<long> n { 0 };
    return n;
}

void* operator new(std::size_t n) { return taken(n); }
void* operator new[](std::size_t n) { return taken(n); }
void operator delete(void* p) noexcept { given(p); }
void operator delete[](void* p) noexcept { given(p); }
void operator delete(void* p, std::size_t) noexcept { given(p); }
void operator delete[](void* p, std::size_t) noexcept { given(p); }
