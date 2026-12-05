// The program's own operator new and delete, counting for TestAllocations.h (moved from Vc2PlayRun.cpp, v664).
#include "TestAllocations.h"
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

void* operator new(std::size_t n) { return taken(n); }
void* operator new[](std::size_t n) { return taken(n); }
void operator delete(void* p) noexcept { given(p); }
void operator delete[](void* p) noexcept { given(p); }
void operator delete(void* p, std::size_t) noexcept { given(p); }
void operator delete[](void* p, std::size_t) noexcept { given(p); }
