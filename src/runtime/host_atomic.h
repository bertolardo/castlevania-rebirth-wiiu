#pragma once

#include <atomic>
#include <cstdint>

#if defined(__WIIU__)
#include <coreinit/atomic64.h>

// libstdc++'s 64-bit std::atomic falls back to __atomic_*_8 on this
// PowerPC toolchain, but devkitPro does not ship libatomic for Espresso.
// CafeOS already provides correctly aligned, SMP-safe 64-bit atomics.
class HostAtomicU64 {
public:
    explicit HostAtomicU64(uint64_t initial = 0) : value_(initial) {}

    uint64_t load(std::memory_order = std::memory_order_seq_cst) const {
        return OSGetAtomic64(&value_);
    }

    void store(uint64_t value,
               std::memory_order = std::memory_order_seq_cst) {
        OSSetAtomic64(&value_, value);
    }

    HostAtomicU64& operator+=(uint64_t value) {
        OSAddAtomic64(reinterpret_cast<volatile int64_t*>(&value_),
                      static_cast<int64_t>(value));
        return *this;
    }

private:
    alignas(8) volatile uint64_t value_;
};
#else
using HostAtomicU64 = std::atomic<uint64_t>;
#endif
